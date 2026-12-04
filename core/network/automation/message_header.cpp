#include "message_header.h"
#include <array>
#include <string_view>

namespace automation {
namespace {

constexpr std::array<std::string_view, 7> message_purpose_names{
    "", "commandRequest", "subscribe", "unsubscribe", "commandResponse", "error", "event",
};

MessagePurpose message_purpose_from_string(std::string_view text) {
    for (size_t index = 1; index < message_purpose_names.size(); index++) {
        if (message_purpose_names[index] == text) {
            return static_cast<MessagePurpose>(index);
        }
    }
    return MessagePurpose::Unknown;
}

struct NativeMessageHeader {
    NativeGstdString request_id;
    MessagePurpose purpose;
    int version;
};
static_assert(sizeof(NativeMessageHeader) == 12);
static_assert(offsetof(NativeMessageHeader, purpose) == 4);
static_assert(offsetof(NativeMessageHeader, version) == 8);

}

bool MessageHeader::deserialize(void *value, MessageHeader &header) {
    void *id = native_json_member(value, "requestId");
    if (!id || !native_json_value_is_string(id)) {
        return false;
    }
    const char *request_id = native_json_string(id);
    header.request_id = request_id ? request_id : "";

    void *purpose = native_json_member(value, "messagePurpose");
    if (!purpose || !native_json_value_is_string(purpose)) {
        return false;
    }
    const char *purpose_name = native_json_string(purpose);
    header.purpose = purpose_name ? message_purpose_from_string(purpose_name) : MessagePurpose::Unknown;

    void *version = native_json_member(value, "version");
    if (!version || !reinterpret_cast<int (*)(void *)>(SEAM_Json_Value_isIntegral)(version)) {
        return false;
    }
    header.version = native_json_value_as_int(version, 0);
    return true;
}

void MessageHeader::serialize(NativeJsonValue &out) const {
    NativeMessageHeader native{{}, purpose, version};
    native_string_construct(&native.request_id, request_id);
    reinterpret_cast<void (*)(NativeJsonValue *, const NativeMessageHeader *)>(
        SEAM_Automation_MessageHeader_serialize)(&out, &native);
    native_string_release(&native.request_id);
}

}
