#ifndef NUMC3DS_AUTOMATION_RESPONSE_H
#define NUMC3DS_AUTOMATION_RESPONSE_H

#include "message_header.h"

namespace automation {

struct Response {
    // constructs a native string, release it with native_string_release
    static void serialize(NativeGstdString &out, const MessageHeader &header, const NativeJsonValue &body);
    static void request_error(NativeGstdString &out, const char *request_id, u32 result,
                              const NativeGstdString &message);
    static void create_event(NativeGstdString &out, const NativeGstdString &event_name, const NativeJsonValue &properties,
                             const NativeJsonValue &measurements);
};

}

#endif
