#include "response.h"
#include "../../commands/native_output.h"

namespace automation {
namespace {

struct NativeFastWriter {
    void *vtable;
    NativeGstdString document;
    bool yaml_compatibility;
};
static_assert(sizeof(NativeFastWriter) == 12);
static_assert(offsetof(NativeFastWriter, document) == 4);
static_assert(offsetof(NativeFastWriter, yaml_compatibility) == 8);

}

void Response::serialize(NativeGstdString &out, const MessageHeader &header, const NativeJsonValue &body) {
    alignas(8) NativeJsonValue root;
    reinterpret_cast<void (*)(NativeJsonValue *, int)>(SEAM_Tag_constructByType)(&root, 0);
    alignas(8) NativeJsonValue header_value;
    header.serialize(header_value);
    native_json_value_assign(native_json_value_insert_cstring(&root, "header"), &header_value);
    native_json_release(&header_value);
    native_json_value_assign(native_json_value_insert_cstring(&root, "body"), &body);

    NativeFastWriter writer;
    reinterpret_cast<void (*)(NativeFastWriter *)>(SEAM_Json_FastWriter_construct)(&writer);
    reinterpret_cast<void (*)(NativeGstdString *, NativeFastWriter *, const NativeJsonValue *)>(
        SEAM_Json_FastWriter_write)(&out, &writer, &root);
    native_string_release(&writer.document);
    native_json_release(&root);
}

void Response::request_error(NativeGstdString &out, const char *request_id, u32 result,
                             const NativeGstdString &message) {
    alignas(8) NativeJsonValue body;
    reinterpret_cast<void (*)(NativeJsonValue *, int)>(SEAM_Tag_constructByType)(&body, 0);

    alignas(8) NativeJsonValue value;
    native_json_value_construct_int(&value, static_cast<int>(native_command_status_code(result)));
    native_json_value_assign(native_json_value_insert_cstring(&body, "statusCode"), &value);
    native_json_release(&value);
    native_json_value_construct_string(&value, &message);
    native_json_value_assign(native_json_value_insert_cstring(&body, "statusMessage"), &value);
    native_json_release(&value);

    serialize(out, {request_id, MessagePurpose::Error, AutomationProtocolVersion}, body);
    native_json_release(&body);
}

void Response::create_event(NativeGstdString &out, const NativeGstdString &event_name, const NativeJsonValue &properties,
                            const NativeJsonValue &measurements) {
    constexpr char empty_guid[] = "00000000-0000-0000-0000-000000000000";
    alignas(8) NativeJsonValue body;
    reinterpret_cast<void (*)(NativeJsonValue *, int)>(SEAM_Tag_constructByType)(&body, 0);
    alignas(8) NativeJsonValue name;
    native_json_value_construct_string(&name, &event_name);
    native_json_value_assign(native_json_value_insert_cstring(&body, "eventName"), &name);
    native_json_release(&name);
    native_json_value_assign(native_json_value_insert_cstring(&body, "properties"), &properties);
    native_json_value_assign(native_json_value_insert_cstring(&body, "measurements"), &measurements);
    serialize(out, {empty_guid, MessagePurpose::Event, AutomationProtocolVersion}, body);
    native_json_release(&body);
}

}
