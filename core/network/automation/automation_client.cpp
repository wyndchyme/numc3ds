#include "automation_client.h"
#include "incoming_message.h"
#include "event_logger.h"
#include "pending_commands.h"
#include "response.h"
#include "websocket_handshake.h"
#include "../../commands/native_output.h"
#include "../../commands/command_origin_vtable.h"
#include "../../commands/client_automation_origin.h"
#include "../../hook_manager.h"
#include "../../runtime/system_tick.h"
#include "../../state.h"
#include <3ds.h>

namespace automation {
namespace {

constexpr unsigned outbound_byte_limit = 512 * 1024;
constexpr unsigned incoming_messages_per_tick = 100;
constexpr unsigned reconnect_limit = 20;
constexpr u64 reconnect_interval = 30ULL * SYSCLOCK_ARM11;

struct OutboundMessage {
    OutboundMessage *next;
    u32 length;
    WebSocketOpcode opcode;
    u8 bytes[];
};

constinit AutomationTransport transport;
constinit SessionCipher cipher;
constinit NativeGstdString key_exchange_request{};
constinit PendingCommands pending_commands;
constinit void *session_client{};
constinit char *session_uri{};
constinit bool replacing{};
constinit unsigned reconnect_attempts{};
constinit u64 reconnect_at{};
constinit OutboundMessage *outbound_head{};
constinit OutboundMessage *outbound_tail{};
constinit unsigned outbound_bytes{};
constinit NuMC3DS_Hook update_hook{};

void pop_outbound() {
    OutboundMessage *message = outbound_head;
    outbound_head = message->next;
    if (!outbound_head) {
        outbound_tail = nullptr;
    }
    outbound_bytes -= sizeof(*message) + message->length;
    s->host.heap_free(message);
}

void clear_responses() {
    while (outbound_head) {
        pop_outbound();
    }
}

void reset_encryption() {
    cipher.reset();
    if (key_exchange_request.handle) {
        native_string_release(&key_exchange_request);
        key_exchange_request = {};
    }
}

void disconnect() {
    event_logger_set_connected(false);
    transport.disconnect();
    pending_commands.clear();
    clear_responses();
    reset_encryption();
    if (session_uri) {
        s->host.heap_free(session_uri);
        session_uri = nullptr;
    }
    replacing = false;
    reconnect_attempts = 0;
    reconnect_at = 0;
    session_client = nullptr;
}

char *copy_uri(std::string_view uri) {
    const size_t size = WebSocketScheme.size() + uri.size();
    auto *copy = static_cast<char *>(s->host.heap_alloc(size + 1));
    if (copy) {
        cp(copy, WebSocketScheme.data(), WebSocketScheme.size());
        cp(copy + WebSocketScheme.size(), uri.data(), uri.size());
        copy[size] = 0;
    }
    return copy;
}

void reconnect() {
    const u64 now = system_tick();
    if (!reconnect_at) {
        if (!transport.retryable_close() || reconnect_attempts >= reconnect_limit) {
            disconnect();
            transport.collect();
            return;
        }
        clear_responses();
        reset_encryption();
        reconnect_at = now + reconnect_interval;
    }
    if (!transport.collect() || now < reconnect_at) {
        return;
    }
    reconnect_at = 0;
    if (transport.connect(session_uri, s->host) == ConnectResult::Started) {
        reconnect_attempts++;
    } else {
        disconnect();
    }
}

void queue_response(std::string_view response, std::string_view request_id = {}) {
    if (!session_client || replacing || transport.state() != TransportState::Connected) {
        return;
    }
    if (response.size() > outbound_byte_limit - outbound_bytes ||
        sizeof(OutboundMessage) > outbound_byte_limit - outbound_bytes - response.size()) {
        transport.disconnect();
        return;
    }
    const unsigned allocation_size = sizeof(OutboundMessage) + response.size();
    auto *message = static_cast<OutboundMessage *>(s->host.heap_alloc(allocation_size));
    if (!message) {
        transport.disconnect();
        return;
    }
    message->next = nullptr;
    message->length = response.size();
    message->opcode = WebSocketOpcode::Text;
    cp(message->bytes, response.data(), response.size());
    const char *exchange_id;
    u32 exchange_id_length;
    const bool exchange_response =
        native_string_view(&key_exchange_request, &exchange_id, &exchange_id_length) && exchange_id_length &&
        request_id == std::string_view(exchange_id, exchange_id_length);
    if (exchange_response) {
        native_string_release(&key_exchange_request);
        key_exchange_request = {};
    } else if (cipher.active()) {
        if (!cipher.encrypt({message->bytes, message->length})) {
            s->host.heap_free(message);
            transport.disconnect();
            return;
        }
        message->opcode = WebSocketOpcode::Binary;
    }
    if (outbound_tail) {
        outbound_tail->next = message;
    } else {
        outbound_head = message;
    }
    outbound_tail = message;
    outbound_bytes += allocation_size;
}

void send_response(const NativeGstdString &request_id, std::string_view response) {
    const char *bytes;
    u32 length;
    queue_response(response, native_string_view(&request_id, &bytes, &length) ? std::string_view(bytes, length)
                                                                            : std::string_view{});
}

void send_event_response(const NativeGstdString &response) {
    const char *bytes;
    u32 length;
    if (native_string_view(&response, &bytes, &length)) {
        queue_response({bytes, length});
    }
}

void flush_responses() {
    while (outbound_head) {
        const auto *message = outbound_head;
        const auto result = transport.send({message->opcode, {message->bytes, message->length}});
        if (result == SendResult::WouldBlock) {
            return;
        }
        if (result != SendResult::Queued) {
            transport.disconnect();
            return;
        }
        pop_outbound();
    }
}

void report_error(const MessageHeader &header, u32 result_address, const char *message_key) {
    NativeGstdString key;
    native_string_construct(&key, message_key);
    NativeGstdString message;
    reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get)(&message, &key, nullptr);
    native_string_release(&key);
    NativeGstdString response;
    Response::request_error(response, header.request_id, native_command_result_at(result_address), message);
    const char *bytes;
    u32 length;
    if (native_string_view(&response, &bytes, &length)) {
        queue_response({bytes, length}, header.request_id);
    }
    native_string_release(&response);
    native_string_release(&message);
}

void enqueue_request(void *client, IncomingMessage &message) {
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getLevel)(client);
    void *player = level ? reinterpret_cast<void *(*)(void *)>(SEAM_Level_getPrimaryLocalPlayer)(level) : nullptr;
    NativeGstdString request_id;
    native_string_construct(&request_id, message.header().request_id);
    auto origin = player ? native_automation_player_origin(player, request_id)
                         : native_client_automation_origin(request_id);
    native_string_release(&request_id);
    if (!pending_commands.enqueue(std::move(origin), *message.body())) {
        report_error(message.header(), SEAM_CommandResult_tooManyPendingRequests, "commands.generic.too.many.requests");
    }
}

void receive_message(void *client, WebSocketMessage frame) {
    if (frame.opcode != WebSocketOpcode::Text && !cipher.active()) {
        return;
    }
    IncomingMessage message;
    switch (message.read(frame.payload)) {
        case IncomingMessageResult::VersionMismatch:
            report_error(message.header(), SEAM_CommandResult_automationVersionMismatch, "commands.generic.protocol.mismatch");
            break;
        case IncomingMessageResult::MalformedBody:
            report_error(message.header(), SEAM_CommandResult_malformedRequest, "commands.generic.malformed.body");
            break;
        case IncomingMessageResult::MalformedPurpose:
            report_error(message.header(), SEAM_CommandResult_malformedRequest, "commands.generic.malformed.type");
            break;
        case IncomingMessageResult::CommandRequest:
            enqueue_request(client, message);
            break;
        case IncomingMessageResult::Subscribe:
            event_logger_subscribe(message.body());
            break;
        case IncomingMessageResult::Unsubscribe:
            event_logger_unsubscribe(message.body());
            break;
        case IncomingMessageResult::Ignore:
            break;
    }
}

void tick(void *client) {
    if (client != session_client) {
        if (session_client) {
            disconnect();
        }
        transport.collect();
        return;
    }
    void *owner = *reinterpret_cast<void **>(static_cast<u8 *>(client) + SEAM_ClientInstance_storageOwnerOffset);
    void *commands = owner ? *reinterpret_cast<void **>(static_cast<u8 *>(owner) + SEAM_StorageOwner_commandsOffset) : nullptr;
    pending_commands.tick(commands, false, send_response);
    if (replacing) {
        if (transport.collect()) {
            replacing = false;
            reset_encryption();
            if (transport.connect(session_uri, s->host) != ConnectResult::Started) {
                disconnect();
            }
        }
        return;
    }
    if (transport.state() == TransportState::Disconnected) {
        reconnect();
        return;
    }
    for (unsigned index = 0; index < incoming_messages_per_tick; index++) {
        WebSocketMessage frame;
        std::span<u8> payload;
        if (!transport.receive(frame, &payload)) {
            break;
        }
        if (cipher.active() && !cipher.decrypt(payload)) {
            transport.disconnect();
        } else {
            receive_message(client, frame);
        }
        transport.consume();
    }
    flush_responses();
}

void client_update(void *client, int paused) {
    event_logger_set_connected(client == session_client && !replacing &&
                               transport.state() == TransportState::Connected);
    reinterpret_cast<decltype(&client_update)>(update_hook.trampoline)(client, paused);
    tick(client);
    if (!event_logger_tick()) {
        disconnect();
    }
}

}

ConnectResult connect(void *client, std::string_view uri) {
    if (!client) {
        return ConnectResult::Unavailable;
    }
    const auto state = connection_state(client);
    if (state == TransportState::Connecting) {
        return ConnectResult::AlreadyConnecting;
    }
    WebSocketEndpoint requested;
    if (!parse_websocket_endpoint(uri, requested)) {
        if (state == TransportState::Connected) {
            transport.close();
            clear_responses();
        }
        return ConnectResult::InvalidUri;
    }
    const bool same_uri = session_uri && requested.uri == std::string_view(session_uri).substr(WebSocketScheme.size());
    if (state == TransportState::Connected && same_uri) {
        return ConnectResult::AlreadyConnected;
    }
    char *copy = copy_uri(requested.uri);
    if (!copy) {
        return ConnectResult::Unavailable;
    }
    const auto result = state == TransportState::Connected ? ConnectResult::Started : transport.connect(copy, s->host);
    if (result != ConnectResult::Started) {
        s->host.heap_free(copy);
        return result;
    }
    if (session_uri) {
        s->host.heap_free(session_uri);
    }
    session_uri = copy;
    session_client = client;
    reconnect_attempts = same_uri ? reconnect_attempts + 1 : 0;
    reconnect_at = 0;
    if (state == TransportState::Connected) {
        replacing = true;
        clear_responses();
        transport.close();
    }
    return ConnectResult::Started;
}

TransportState connection_state(void *client) {
    if (!client || client != session_client) {
        return TransportState::Disconnected;
    }
    return replacing ? TransportState::Connecting : transport.state();
}

void disconnect_client(void *client) {
    if (client == session_client) {
        transport.close();
    }
}

KeyExchangeResult enable_encryption(void *origin, std::string_view peer_key, std::string_view salt,
                                    std::span<char> public_key) {
    const auto result = cipher.exchange(peer_key, salt, public_key);
    if (result == KeyExchangeResult::Success) {
        if (key_exchange_request.handle) {
            native_string_release(&key_exchange_request);
        }
        const auto *vtable = *static_cast<void ***>(origin);
        const auto *request_id = reinterpret_cast<const NativeGstdString *(*)(void *)>(
            vtable[COMMAND_ORIGIN_VTBL_REQUEST_ID])(origin);
        reinterpret_cast<void *(*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(&key_exchange_request, request_id);
    } else if (!cipher.active()) {
        reset_encryption();
    }
    return result;
}

int install_client() {
    const int result = hook_install_layer_pair(&update_hook, SEAM_ClientInstance_update, client_update, 0xE92D4010u,
                                               0xE1A04000u);
    if (result) {
        return result;
    }
    int output_result = install_command_response_sink(send_response);
    if (!output_result) {
        output_result = install_event_logger(send_event_response);
    }
    if (output_result) {
        hook_manager_remove(&update_hook);
    }
    return output_result;
}

}
