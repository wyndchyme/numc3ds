#ifndef NUMC3DS_WEBSOCKET_MESSAGE_H
#define NUMC3DS_WEBSOCKET_MESSAGE_H

#include "websocket_frame.h"
#include <array>

namespace automation {

enum class WebSocketReceiveResult { NeedMore, Message, Control, ProtocolError, MessageTooLarge };

struct WebSocketMessage {
    WebSocketOpcode opcode;
    std::span<const u8> payload;
};

using WebSocketWrite = int (*)(void *context, const u8 *bytes, size_t size);
using WebSocketMask = bool (*)(std::span<u8, 4> mask);

bool send_websocket_message(WebSocketWrite write, void *context, WebSocketMask make_mask, WebSocketMessage message,
                            size_t max_frame_size);

class WebSocketReceiver {
   public:
    // the message buffer must outlive the receiver, returned payloads are borrowed until the next receive
    explicit WebSocketReceiver(std::span<u8> message_buffer) : message_(message_buffer) {}
    WebSocketReceiveResult receive(std::span<const u8> &input, WebSocketMessage &output);

   private:
    WebSocketReceiveResult read_header(std::span<const u8> &input);

    std::span<u8> message_;
    std::array<u8, MaxServerFrameHeader> header_{};
    std::array<u8, 125> control_{};
    WebSocketFrame frame_{};
    size_t message_size_{};
    size_t payload_size_{};
    unsigned header_size_{};
    WebSocketOpcode message_opcode_{WebSocketOpcode::Continuation};
    bool reading_payload_{};
};

}

#endif
