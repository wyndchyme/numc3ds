#include "websocket_frame.h"

namespace automation {
namespace {

bool valid_opcode(WebSocketOpcode opcode) {
    switch (opcode) {
        case WebSocketOpcode::Continuation:
        case WebSocketOpcode::Text:
        case WebSocketOpcode::Binary:
        case WebSocketOpcode::Close:
        case WebSocketOpcode::Ping:
        case WebSocketOpcode::Pong:
            return true;
    }
    return false;
}

bool valid_frame(const WebSocketFrame &frame) {
    if (!valid_opcode(frame.opcode) || frame.length >> 63) {
        return false;
    }
    if (static_cast<u8>(frame.opcode) < static_cast<u8>(WebSocketOpcode::Close)) {
        return true;
    }
    return frame.final && frame.length <= 125 && (frame.opcode != WebSocketOpcode::Close || frame.length != 1);
}

}

FrameHeaderResult read_server_frame_header(std::span<const u8> bytes, WebSocketFrame &frame, unsigned &consumed) {
    consumed = 0;
    if (bytes.size() < 2) {
        return FrameHeaderResult::Incomplete;
    }
    if ((bytes[0] & 0x70) || (bytes[1] & 0x80)) {
        return FrameHeaderResult::Invalid;
    }
    const u8 indicator = bytes[1];
    const unsigned length_bytes = indicator == 127 ? 8 : indicator == 126 ? 2 : 0;
    if (bytes.size() < 2 + length_bytes) {
        return FrameHeaderResult::Incomplete;
    }
    u64 length = indicator;
    if (length_bytes) {
        length = 0;
        for (unsigned index = 0; index < length_bytes; ++index) {
            length = (length << 8) | bytes[2 + index];
        }
        if (length < (length_bytes == 2 ? 126u : 65536u)) {
            return FrameHeaderResult::Invalid;
        }
    }
    const WebSocketFrame parsed{static_cast<WebSocketOpcode>(bytes[0] & 0x0f), (bytes[0] & 0x80) != 0, length};
    if (!valid_frame(parsed)) {
        return FrameHeaderResult::Invalid;
    }
    consumed = 2 + length_bytes;
    frame = parsed;
    return FrameHeaderResult::Ready;
}

unsigned write_client_frame_header(std::span<u8, MaxClientFrameHeader> bytes, const WebSocketFrame &frame,
                                   std::span<const u8, 4> mask) {
    if (!valid_frame(frame)) {
        return 0;
    }
    bytes[0] = static_cast<u8>(frame.opcode) | (frame.final ? 0x80 : 0);
    const unsigned length_bytes = frame.length > 65535 ? 8 : frame.length > 125 ? 2 : 0;
    const u8 indicator = length_bytes == 8 ? 127 : length_bytes == 2 ? 126 : static_cast<u8>(frame.length);
    bytes[1] = indicator | 0x80;
    for (unsigned index = 0; index < length_bytes; ++index) {
        bytes[2 + index] = static_cast<u8>(frame.length >> (8 * (length_bytes - index - 1)));
    }
    const unsigned mask_offset = 2 + length_bytes;
    for (unsigned index = 0; index < mask.size(); ++index) {
        bytes[mask_offset + index] = mask[index];
    }
    return mask_offset + mask.size();
}

void mask_frame_payload(std::span<u8> payload, std::span<const u8, 4> mask, u64 offset) {
    for (auto &byte : payload) {
        byte ^= mask[offset++ & 3];
    }
}

}
