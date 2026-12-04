#ifndef NUMC3DS_WEBSOCKET_CLIENT_H
#define NUMC3DS_WEBSOCKET_CLIENT_H

#include "websocket_message.h"
#include "../platform/soc_stream.h"
#include <string_view>

namespace automation {

enum class WebSocketOpenResult { Connected, InvalidUri, TransportError, UpgradeError };
enum class WebSocketPollResult { Idle, Message, Closed, TransportError, ProtocolError, MessageTooLarge, InvalidText };

// use a client on one socket worker, the message buffer and cancellation flag must outlive its connection
class WebSocketClient {
   public:
    explicit WebSocketClient(std::span<u8> message_buffer) : message_buffer_(message_buffer), receiver_(message_buffer) {
        stream_.socket = -1;
    }
    ~WebSocketClient();
    WebSocketClient(const WebSocketClient &) = delete;
    WebSocketClient &operator=(const WebSocketClient &) = delete;

    WebSocketOpenResult open(std::string_view uri, std::string_view subprotocol, u64 deadline,
                             const std::atomic<u32> *cancel);
    bool send(WebSocketMessage message, u64 deadline);
    // a returned payload is valid until the next poll or open call
    WebSocketPollResult poll(WebSocketMessage &message, u64 control_deadline);
    bool request_close(u64 deadline);
    u16 peer_close_code() const { return peer_close_code_; }

   private:
    enum class State { Closed, Open, Closing };

    bool write_message(WebSocketMessage message, u64 deadline);
    WebSocketPollResult process_control(WebSocketMessage &message, u64 deadline);
    WebSocketPollResult fail_protocol(WebSocketPollResult result, u16 code, u64 deadline);
    void close_socket();

    std::span<u8> message_buffer_;
    WebSocketReceiver receiver_;
    SocStream stream_{};
    std::array<u8, 4096> buffer_{};
    std::span<const u8> pending_{};
    State state_{State::Closed};
    u16 peer_close_code_{};
};

}

#endif
