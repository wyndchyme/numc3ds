#include "websocket_client.h"
#include "websocket_handshake.h"
#include "../auth/identity.h"
#include <algorithm>

namespace automation {
namespace {

constexpr u64 idle_deadline = UINT64_MAX;
constexpr size_t max_frame_size = UINT32_MAX;
constexpr u16 close_normal = 1000;
constexpr u16 close_protocol_error = 1002;
constexpr u16 close_invalid_text = 1007;
constexpr u16 close_message_too_large = 1009;

bool random_mask(std::span<u8, 4> bytes) {
    return identity_random_bytes(bytes.data(), bytes.size()) != 0;
}

bool write_request(SocStream &stream, std::span<const u8> bytes) {
    while (!bytes.empty()) {
        const int count = soc_stream_write(&stream, bytes.data(), bytes.size());
        if (count <= 0 || static_cast<size_t>(count) > bytes.size()) {
            return false;
        }
        bytes = bytes.subspan(static_cast<size_t>(count));
    }
    return true;
}

bool valid_close_code(u16 code) {
    return (code >= 1000 && code <= 1014 && code != 1004 && code != 1005 && code != 1006) ||
           (code >= 3000 && code <= 4999);
}

bool valid_utf8(std::span<const u8> bytes) {
    while (!bytes.empty()) {
        const u8 first = bytes.front();
        bytes = bytes.subspan(1);
        if (first < 0x80) {
            continue;
        }
        if (first < 0xc2 || first > 0xf4) {
            return false;
        }
        const unsigned count = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        if (bytes.size() < count) {
            return false;
        }
        const u8 second = bytes.front();
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
            (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90)) {
            return false;
        }
        for (const u8 byte : bytes.first(count)) {
            if ((byte & 0xc0) != 0x80) {
                return false;
            }
        }
        bytes = bytes.subspan(count);
    }
    return true;
}

std::array<u8, 2> close_payload(u16 code) {
    return {static_cast<u8>(code >> 8), static_cast<u8>(code)};
}

}

WebSocketClient::~WebSocketClient() {
    close_socket();
}

WebSocketOpenResult WebSocketClient::open(std::string_view uri, std::string_view subprotocol, u64 deadline,
                                          const std::atomic<u32> *cancel) {
    close_socket();
    peer_close_code_ = 0;
    receiver_ = WebSocketReceiver(message_buffer_);
    WebSocketEndpoint endpoint;
    if (!parse_websocket_endpoint(uri, endpoint)) {
        return WebSocketOpenResult::InvalidUri;
    }
    WebSocketHandshake handshake;
    std::array<u8, 16> nonce;
    if (!identity_random_bytes(nonce.data(), nonce.size()) || !make_websocket_handshake(nonce, handshake)) {
        return WebSocketOpenResult::UpgradeError;
    }
    char host[MaxWebSocketHostBytes + 1];
    std::copy(endpoint.host.begin(), endpoint.host.end(), host);
    host[endpoint.host.size()] = 0;
    auto request = std::span(reinterpret_cast<char *>(buffer_.data()), buffer_.size());
    const size_t request_size = write_websocket_upgrade(request, endpoint, handshake, subprotocol);
    if (!request_size) {
        return WebSocketOpenResult::UpgradeError;
    }
    if (!soc_stream_open(&stream_, host, endpoint.port, deadline, cancel)) {
        return WebSocketOpenResult::TransportError;
    }
    if (!write_request(stream_, std::span(buffer_).first(request_size))) {
        close_socket();
        return WebSocketOpenResult::TransportError;
    }
    size_t used = 0;
    while (used < buffer_.size()) {
        const int count = soc_stream_read(&stream_, buffer_.data() + used, buffer_.size() - used);
        if (count <= 0) {
            close_socket();
            return WebSocketOpenResult::TransportError;
        }
        used += static_cast<size_t>(count);
        size_t consumed;
        const auto result = read_websocket_upgrade(request.first(used), handshake, subprotocol, consumed);
        if (result == UpgradeResult::Ready) {
            pending_ = std::span(buffer_).subspan(consumed, used - consumed);
            stream_.deadline = idle_deadline;
            state_ = State::Open;
            return WebSocketOpenResult::Connected;
        }
        if (result == UpgradeResult::Invalid) {
            break;
        }
    }
    close_socket();
    return WebSocketOpenResult::UpgradeError;
}

bool WebSocketClient::write_message(WebSocketMessage message, u64 deadline) {
    const u64 previous_deadline = stream_.deadline;
    stream_.deadline = std::min(previous_deadline, deadline);
    if (!send_websocket_message(soc_stream_write, &stream_, random_mask, message, max_frame_size)) {
        close_socket();
        return false;
    }
    stream_.deadline = previous_deadline;
    return true;
}

bool WebSocketClient::send(WebSocketMessage message, u64 deadline) {
    return state_ == State::Open &&
           (message.opcode == WebSocketOpcode::Text || message.opcode == WebSocketOpcode::Binary) &&
           write_message(message, deadline);
}

bool WebSocketClient::request_close(u64 deadline) {
    if (state_ == State::Open) {
        const auto payload = close_payload(close_normal);
        if (!write_message({WebSocketOpcode::Close, payload}, deadline)) {
            return false;
        }
        stream_.deadline = deadline;
        state_ = State::Closing;
    }
    return true;
}

WebSocketPollResult WebSocketClient::process_control(WebSocketMessage &message, u64 deadline) {
    if (message.opcode == WebSocketOpcode::Close) {
        if (!message.payload.empty()) {
            const u16 code = static_cast<u16>((message.payload[0] << 8) | message.payload[1]);
            if (!valid_close_code(code)) {
                return fail_protocol(WebSocketPollResult::ProtocolError, close_protocol_error, deadline);
            }
            if (!valid_utf8(message.payload.subspan(2))) {
                return fail_protocol(WebSocketPollResult::InvalidText, close_invalid_text, deadline);
            }
            peer_close_code_ = code;
        }
        if (state_ == State::Open && !write_message(message, deadline)) {
            return WebSocketPollResult::TransportError;
        }
        close_socket();
        return WebSocketPollResult::Closed;
    }
    if (message.opcode == WebSocketOpcode::Ping &&
        !write_message({WebSocketOpcode::Pong, message.payload}, deadline)) {
        return WebSocketPollResult::TransportError;
    }
    return WebSocketPollResult::Idle;
}

WebSocketPollResult WebSocketClient::fail_protocol(WebSocketPollResult result, u16 code, u64 deadline) {
    if (state_ == State::Open) {
        const auto payload = close_payload(code);
        write_message({WebSocketOpcode::Close, payload}, deadline);
    }
    close_socket();
    return result;
}

WebSocketPollResult WebSocketClient::poll(WebSocketMessage &message, u64 control_deadline) {
    message = {WebSocketOpcode::Close, {}};
    if (state_ == State::Closed) {
        return WebSocketPollResult::Closed;
    }
    if (pending_.empty()) {
        const int count = soc_stream_try_read(&stream_, buffer_.data(), buffer_.size());
        if (count == SocStreamWouldBlock) {
            return WebSocketPollResult::Idle;
        }
        if (count <= 0) {
            const bool closing = state_ == State::Closing;
            close_socket();
            return closing ? WebSocketPollResult::Closed : WebSocketPollResult::TransportError;
        }
        pending_ = std::span(buffer_).first(static_cast<size_t>(count));
    }
    while (!pending_.empty()) {
        switch (receiver_.receive(pending_, message)) {
            case WebSocketReceiveResult::NeedMore:
                return WebSocketPollResult::Idle;
            case WebSocketReceiveResult::ProtocolError:
                return fail_protocol(WebSocketPollResult::ProtocolError, close_protocol_error, control_deadline);
            case WebSocketReceiveResult::MessageTooLarge:
                return fail_protocol(WebSocketPollResult::MessageTooLarge, close_message_too_large, control_deadline);
            case WebSocketReceiveResult::Control: {
                const auto result = process_control(message, control_deadline);
                if (result != WebSocketPollResult::Idle) {
                    return result;
                }
                break;
            }
            case WebSocketReceiveResult::Message:
                if (message.opcode == WebSocketOpcode::Text && !valid_utf8(message.payload)) {
                    return fail_protocol(WebSocketPollResult::InvalidText, close_invalid_text, control_deadline);
                }
                if (state_ == State::Open) {
                    return WebSocketPollResult::Message;
                }
                break;
        }
    }
    return WebSocketPollResult::Idle;
}

void WebSocketClient::close_socket() {
    soc_stream_close(&stream_);
    stream_.cancel = nullptr;
    pending_ = {};
    state_ = State::Closed;
}

}
