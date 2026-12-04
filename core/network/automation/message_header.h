#ifndef NUMC3DS_AUTOMATION_MESSAGE_HEADER_H
#define NUMC3DS_AUTOMATION_MESSAGE_HEADER_H

#include "../../util/native_json.h"

namespace automation {

inline constexpr int AutomationProtocolVersion = 1;

enum class MessagePurpose : u8 {
    Unknown,
    CommandRequest,
    Subscribe,
    Unsubscribe,
    CommandResponse,
    Error,
    Event,
};

struct MessageHeader {
    const char *request_id = "";
    MessagePurpose purpose = MessagePurpose::Unknown;
    int version = AutomationProtocolVersion;

    // the request ID borrows storage from the input JSON value
    static bool deserialize(void *value, MessageHeader &header);
    // constructs a JSON value in caller storage
    void serialize(NativeJsonValue &out) const;
};

}

#endif
