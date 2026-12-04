#include "websocket_message.h"
#include <algorithm>

namespace automation {
namespace {

bool is_control(WebSocketOpcode opcode) {
    return static_cast<u8>(opcode) >= static_cast<u8>(WebSocketOpcode::Close);
}

bool write_all(WebSocketWrite write, void *context, std::span<const u8> bytes) {
    while (!bytes.empty()) {
        const int written = write(context, bytes.data(), bytes.size());
        if (written <= 0 || static_cast<size_t>(written) > bytes.size()) {
            return false;
        }
        bytes = bytes.subspan(static_cast<size_t>(written));
    }
    return true;
}

bool send_frame(WebSocketWrite write, void *context, WebSocketMask make_mask, const WebSocketFrame &frame,
                std::span<const u8> payload) {
    std::array<u8, 4> mask;
    if (!make_mask(mask)) {
        return false;
    }
    std::array<u8, MaxClientFrameHeader> header;
    const unsigned header_size = write_client_frame_header(header, frame, mask);
    if (!header_size || !write_all(write, context, std::span(header).first(header_size))) {
        return false;
    }
    std::array<u8, 1024> buffer;
    size_t offset = 0;
    while (offset < payload.size()) {
        const auto size = std::min(payload.size() - offset, buffer.size());
        auto chunk = std::span(buffer).first(size);
        std::copy_n(payload.begin() + offset, size, chunk.begin());
        mask_frame_payload(chunk, mask, offset);
        if (!write_all(write, context, chunk)) {
            return false;
        }
        offset += size;
    }
    return true;
}

}

bool send_websocket_message(WebSocketWrite write, void *context, WebSocketMask make_mask, WebSocketMessage message,
                            size_t max_frame_size) {
    if (!write || !make_mask || !max_frame_size || message.opcode == WebSocketOpcode::Continuation) {
        return false;
    }
    if (is_control(message.opcode)) {
        return send_frame(write, context, make_mask, {message.opcode, true, message.payload.size()}, message.payload);
    }
    auto opcode = message.opcode;
    do {
        const size_t count = std::min(message.payload.size(), max_frame_size);
        const WebSocketFrame frame{opcode, count == message.payload.size(), count};
        if (!send_frame(write, context, make_mask, frame, message.payload.first(count))) {
            return false;
        }
        message.payload = message.payload.subspan(count);
        opcode = WebSocketOpcode::Continuation;
    } while (!message.payload.empty());
    return true;
}

WebSocketReceiveResult WebSocketReceiver::read_header(std::span<const u8> &input) {
    while (!input.empty() && header_size_ < header_.size()) {
        header_[header_size_++] = input.front();
        input = input.subspan(1);
        unsigned consumed;
        const auto result = read_server_frame_header(std::span(header_).first(header_size_), frame_, consumed);
        if (result == FrameHeaderResult::Invalid) {
            return WebSocketReceiveResult::ProtocolError;
        }
        if (result == FrameHeaderResult::Incomplete) {
            continue;
        }
        if (!is_control(frame_.opcode)) {
            const bool continuation = frame_.opcode == WebSocketOpcode::Continuation;
            const bool fragmented = message_opcode_ != WebSocketOpcode::Continuation;
            if (continuation != fragmented) {
                return WebSocketReceiveResult::ProtocolError;
            }
            if (frame_.length > message_.size() - message_size_) {
                return WebSocketReceiveResult::MessageTooLarge;
            }
            if (!continuation) {
                message_opcode_ = frame_.opcode;
            }
        }
        header_size_ = 0;
        payload_size_ = 0;
        reading_payload_ = true;
        return WebSocketReceiveResult::NeedMore;
    }
    return WebSocketReceiveResult::NeedMore;
}

WebSocketReceiveResult WebSocketReceiver::receive(std::span<const u8> &input, WebSocketMessage &output) {
    for (;;) {
        if (!reading_payload_) {
            const auto result = read_header(input);
            if (result != WebSocketReceiveResult::NeedMore || !reading_payload_) {
                return result;
            }
        }
        const bool control = is_control(frame_.opcode);
        const size_t frame_size = static_cast<size_t>(frame_.length);
        const size_t copy_size = std::min(input.size(), frame_size - payload_size_);
        if (copy_size) {
            auto destination = control ? std::span(control_).subspan(payload_size_)
                                       : message_.subspan(message_size_ + payload_size_);
            std::copy_n(input.begin(), copy_size, destination.begin());
            input = input.subspan(copy_size);
            payload_size_ += copy_size;
        }
        if (payload_size_ != frame_size) {
            return WebSocketReceiveResult::NeedMore;
        }
        reading_payload_ = false;
        if (control) {
            output = {frame_.opcode, std::span(control_).first(frame_size)};
            return WebSocketReceiveResult::Control;
        }
        message_size_ += frame_size;
        if (frame_.final) {
            output = {message_opcode_, message_.first(message_size_)};
            message_opcode_ = WebSocketOpcode::Continuation;
            message_size_ = 0;
            return WebSocketReceiveResult::Message;
        }
    }
}

}
