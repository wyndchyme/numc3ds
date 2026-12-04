#include "incoming_message.h"

namespace automation {

IncomingMessage::~IncomingMessage() {
    if (has_root_) {
        native_json_release(&root_);
    }
}

IncomingMessageResult IncomingMessage::read(std::span<const u8> json) {
    if (has_root_) {
        native_json_release(&root_);
    }
    header_ = {};
    body_ = nullptr;
    has_root_ = native_json_parse_strict(json.data(), json.size(), &root_);
    if (!has_root_) {
        return IncomingMessageResult::Ignore;
    }
    void *header_value = native_json_member(&root_, "header");
    if (!native_json_is_object(header_value) || !MessageHeader::deserialize(header_value, header_)) {
        return IncomingMessageResult::Ignore;
    }
    if (header_.version != AutomationProtocolVersion) {
        return IncomingMessageResult::VersionMismatch;
    }
    void *body_value = native_json_member(&root_, "body");
    if (!native_json_is_object(body_value)) {
        return IncomingMessageResult::MalformedBody;
    }
    body_ = static_cast<NativeJsonValue *>(body_value);
    switch (header_.purpose) {
        case MessagePurpose::CommandRequest:
            return IncomingMessageResult::CommandRequest;
        case MessagePurpose::Subscribe:
            return IncomingMessageResult::Subscribe;
        case MessagePurpose::Unsubscribe:
            return IncomingMessageResult::Unsubscribe;
        default:
            return IncomingMessageResult::MalformedPurpose;
    }
}

}
