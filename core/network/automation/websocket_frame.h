#ifndef NUMC3DS_WEBSOCKET_FRAME_H
#define NUMC3DS_WEBSOCKET_FRAME_H

#include <3ds/types.h>
#include <span>

namespace automation {

enum class WebSocketOpcode : u8 { Continuation = 0, Text = 1, Binary = 2, Close = 8, Ping = 9, Pong = 10 };
enum class FrameHeaderResult { Incomplete, Invalid, Ready };

struct WebSocketFrame {
    WebSocketOpcode opcode;
    bool final;
    u64 length;
};

inline constexpr unsigned MaxServerFrameHeader = 10;
inline constexpr unsigned MaxClientFrameHeader = 14;

FrameHeaderResult read_server_frame_header(std::span<const u8> bytes, WebSocketFrame &frame, unsigned &consumed);
unsigned write_client_frame_header(std::span<u8, MaxClientFrameHeader> bytes, const WebSocketFrame &frame,
                                   std::span<const u8, 4> mask);
void mask_frame_payload(std::span<u8> payload, std::span<const u8, 4> mask, u64 offset);

}

#endif
