#ifndef NUMC3DS_AUTOMATION_INCOMING_MESSAGE_H
#define NUMC3DS_AUTOMATION_INCOMING_MESSAGE_H

#include "message_header.h"
#include <span>

namespace automation {

enum class IncomingMessageResult {
    Ignore,
    VersionMismatch,
    MalformedBody,
    MalformedPurpose,
    CommandRequest,
    Subscribe,
    Unsubscribe,
};

class IncomingMessage {
   public:
    IncomingMessage() = default;
    ~IncomingMessage();
    IncomingMessage(const IncomingMessage &) = delete;
    IncomingMessage &operator=(const IncomingMessage &) = delete;

    IncomingMessageResult read(std::span<const u8> json);
    const MessageHeader &header() const { return header_; }
    NativeJsonValue *body() const { return body_; }

   private:
    alignas(8) NativeJsonValue root_{};
    MessageHeader header_{};
    NativeJsonValue *body_{};
    bool has_root_{};
};

}

#endif
