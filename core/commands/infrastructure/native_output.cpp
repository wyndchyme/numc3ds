#include "../../seams.h"
#include "../native_output.h"
#include "../native_property_bag.h"
#include "../../util/native_json.h"

using JsonValueDtorFn = void (*)(void *);

u32 native_command_result_at(u32 address) {
    if (address < SEAM_Process_imageBase || address >= 0x01000000u) {
        return 1u;
    }
    volatile u8 *bytes = reinterpret_cast<volatile u8 *>(address);
    return static_cast<u32>(bytes[0]) | (static_cast<u32>(bytes[1]) << 8) | (static_cast<u32>(bytes[2]) << 16) |
           (static_cast<u32>(bytes[3]) << 24);
}

u32 native_command_result_success() {
    return native_command_result_at(SEAM_CommandResult_success);
}
u32 native_command_result_error() {
    return native_command_result_at(SEAM_CommandResult_syntax);
}
u32 native_command_result_not_found() {
    return native_command_result_at(SEAM_CommandResult_notFound);
}
u32 native_command_result_permission() {
    return native_command_result_at(SEAM_CommandResult_permission);
}
u32 native_command_status_code(u32 result) {
    u32 status = (result >> 16) & 0xffffu;
    status |= ((result >> 8) & 0xffu) << 16;
    if ((result & 0xffu) == 0) {
        status |= 0x80000000u;
    }
    return status;
}

u32 native_command_output_error(void *output, const char *key_text, const char *argument_text) {
    const u32 result = native_command_result_at(SEAM_CommandResult_executionFail);
    native_output_set_status(output, native_command_status_code(result), key_text);
    if (argument_text) {
        const char *arguments[] = {argument_text};
        native_bag_set_result_list(output, "errorMsgParams", arguments, 1);
    }
    return result;
}

static void set_json_value(void *bag, const char *name, void *value) {
    NativeGstdString key = {};
    u32 key_scratch = 0;
    if (!bag || !name || !value) {
        return;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&key, name, &key_scratch);
    void *slot = native_json_value_insert(static_cast<u8 *>(bag) + SEAM_CommandPropertyBag_jsonOffset, &key);
    if (slot) {
        native_json_value_assign(slot, value);
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&key);
}

void native_output_set_status(void *bag, u32 status_code, const char *message) {
    NativeJsonValue value;
    NativeGstdString string = {};
    u32 string_scratch = 0;
    if (!bag) {
        return;
    }
    zero(&value, sizeof(value));
    native_json_value_construct_int(&value, static_cast<int>(status_code));
    set_json_value(bag, "statusCode", &value);
    reinterpret_cast<JsonValueDtorFn>(SEAM_Tag_destructByType)(&value);
    if (message) {
        zero(&value, sizeof(value));
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&string, message, &string_scratch);
        native_json_value_construct_string(&value, &string);
        set_json_value(bag, "statusMessage", &value);
        reinterpret_cast<JsonValueDtorFn>(SEAM_Tag_destructByType)(&value);
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&string);
    }
}

const char *native_output_message(void *bag) {
    return native_bag_get_string(bag, "statusMessage");
}
