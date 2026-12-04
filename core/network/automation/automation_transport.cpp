#include "automation_transport.h"
#include "websocket_handshake.h"
#include "../../util/string_util.h"
extern "C" {
#include <3ds/os.h>
}

namespace automation {
namespace {

constexpr u32 max_message_bytes = 256 * 1024;
constexpr u32 worker_stack_bytes = 16 * 1024;
constexpr int worker_priority = 0x31;
constexpr s64 poll_interval_ns = 10'000'000;
constexpr u16 connection_lost_close_code = 4999;

u64 deadline(unsigned seconds) {
    return svcGetSystemTick() + static_cast<u64>(seconds) * SYSCLOCK_ARM11;
}

}

bool AutomationTransport::MessageSlot::publish(WebSocketMessage message, const NuMC3DS_HostAbi &host) {
    if (message.payload.size() > max_message_bytes) {
        return false;
    }
    if (!message.payload.empty()) {
        data = static_cast<u8 *>(host.heap_alloc(message.payload.size()));
        if (!data) {
            return false;
        }
        cp(data, message.payload.data(), message.payload.size());
    }
    size = message.payload.size();
    opcode = message.opcode;
    ready.store(true, std::memory_order_release);
    return true;
}

WebSocketMessage AutomationTransport::MessageSlot::view() const {
    return {opcode, std::span<const u8>(data, size)};
}

void AutomationTransport::MessageSlot::consume(const NuMC3DS_HostAbi &host) {
    if (data) {
        host.heap_free(data);
        data = nullptr;
    }
    size = 0;
    ready.store(false, std::memory_order_release);
}

ConnectResult AutomationTransport::connect(std::string_view uri, const NuMC3DS_HostAbi &host) {
    switch (state()) {
        case TransportState::Connecting:
            return ConnectResult::AlreadyConnecting;
        case TransportState::Connected:
            return ConnectResult::AlreadyConnected;
        case TransportState::Disconnected:
            break;
    }
    WebSocketEndpoint endpoint;
    if (!parse_websocket_endpoint(uri, endpoint)) {
        return ConnectResult::InvalidUri;
    }
    uri = endpoint.uri;
    if (!collect() || !host.heap_alloc || !host.heap_free || !worker_signal_init(&wake_)) {
        return ConnectResult::Unavailable;
    }

    host_ = &host;
    const size_t uri_size = WebSocketScheme.size() + uri.size();
    uri_ = static_cast<char *>(host.heap_alloc(uri_size + 1));
    receive_buffer_ = static_cast<u8 *>(host.heap_alloc(max_message_bytes));
    if (!uri_ || !receive_buffer_) {
        release();
        return ConnectResult::Unavailable;
    }
    cp(uri_, WebSocketScheme.data(), WebSocketScheme.size());
    cp(uri_ + WebSocketScheme.size(), uri.data(), uri.size());
    uri_[uri_size] = 0;
    cancel_.store(0, std::memory_order_relaxed);
    close_requested_.store(false, std::memory_order_relaxed);
    retryable_close_.store(false, std::memory_order_relaxed);
    open_result_.store(NoOpenResult, std::memory_order_relaxed);
    state_.store(TransportState::Connecting, std::memory_order_release);
    if (!sdk_thread_start(&worker_, &host, thread_entry, this, worker_stack_bytes, worker_priority,
                          SDK_THREAD_BACKGROUND_CORE)) {
        state_.store(TransportState::Disconnected, std::memory_order_release);
        release();
        return ConnectResult::Unavailable;
    }
    return ConnectResult::Started;
}

TransportState AutomationTransport::state() const {
    return state_.load(std::memory_order_acquire);
}

bool AutomationTransport::retryable_close() const {
    return retryable_close_.load(std::memory_order_acquire);
}

std::optional<WebSocketOpenResult> AutomationTransport::take_open_result() {
    const u32 result = open_result_.exchange(NoOpenResult, std::memory_order_acq_rel);
    if (result == NoOpenResult) {
        return std::nullopt;
    }
    return static_cast<WebSocketOpenResult>(result);
}

void AutomationTransport::disconnect() {
    if (worker_.task) {
        cancel_.store(1, std::memory_order_release);
        worker_signal_notify(&wake_);
    }
}

void AutomationTransport::close() {
    if (worker_.task) {
        close_requested_.store(true, std::memory_order_release);
        worker_signal_notify(&wake_);
    }
}

bool AutomationTransport::collect() {
    if (!worker_.task) {
        return true;
    }
    if (state() != TransportState::Disconnected || sdk_thread_join(&worker_, 0) != 1) {
        return false;
    }
    release();
    return true;
}

SendResult AutomationTransport::send(WebSocketMessage message) {
    if (state() != TransportState::Connected) {
        return SendResult::Disconnected;
    }
    if (outgoing_.ready.load(std::memory_order_acquire)) {
        return SendResult::WouldBlock;
    }
    if (!outgoing_.publish(message, *host_)) {
        return SendResult::Unavailable;
    }
    worker_signal_notify(&wake_);
    return SendResult::Queued;
}

bool AutomationTransport::receive(WebSocketMessage &message, std::span<u8> *mutable_payload) {
    if (!incoming_.ready.load(std::memory_order_acquire)) {
        return false;
    }
    message = incoming_.view();
    if (mutable_payload) {
        *mutable_payload = {incoming_.data, incoming_.size};
    }
    return true;
}

void AutomationTransport::consume() {
    incoming_.consume(*host_);
    worker_signal_notify(&wake_);
}

void AutomationTransport::thread_entry(void *context) {
    static_cast<AutomationTransport *>(context)->run();
}

void AutomationTransport::run() {
    {
        WebSocketClient client(std::span(receive_buffer_, max_message_bytes));
        const auto result = client.open(uri_, {}, deadline(10), &cancel_);
        if (result == WebSocketOpenResult::Connected) {
            state_.store(TransportState::Connected, std::memory_order_release);
        }
        open_result_.store(static_cast<u32>(result), std::memory_order_release);
        if (result == WebSocketOpenResult::Connected) {
            retryable_close_.store(exchange(client), std::memory_order_release);
        }
    }
    state_.store(TransportState::Disconnected, std::memory_order_release);
}

bool AutomationTransport::exchange(WebSocketClient &client) {
    while (!cancel_.load(std::memory_order_acquire)) {
        if (close_requested_.load(std::memory_order_acquire)) {
            client.request_close(deadline(1));
            return false;
        }
        if (outgoing_.ready.load(std::memory_order_acquire)) {
            const bool sent = client.send(outgoing_.view(), deadline(10));
            outgoing_.consume(*host_);
            if (!sent) {
                return !cancel_.load(std::memory_order_acquire);
            }
        }
        if (!incoming_.ready.load(std::memory_order_acquire)) {
            WebSocketMessage message;
            const auto result = client.poll(message, deadline(10));
            if (result == WebSocketPollResult::Message) {
                if (!incoming_.publish(message, *host_)) {
                    return false;
                }
            } else if (result != WebSocketPollResult::Idle) {
                return !cancel_.load(std::memory_order_acquire) &&
                       (result == WebSocketPollResult::TransportError ||
                        (result == WebSocketPollResult::Closed && client.peer_close_code() == connection_lost_close_code));
            }
        }
        worker_signal_wait(&wake_, poll_interval_ns);
    }
    return false;
}

void AutomationTransport::release() {
    incoming_.consume(*host_);
    outgoing_.consume(*host_);
    if (uri_) {
        host_->heap_free(uri_);
        uri_ = nullptr;
    }
    if (receive_buffer_) {
        host_->heap_free(receive_buffer_);
        receive_buffer_ = nullptr;
    }
    host_ = nullptr;
    worker_signal_close(&wake_);
}

}
