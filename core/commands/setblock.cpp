#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
int cmd_setblock(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int pos[3];
    int data_value = 0;
    unsigned char data = 0;
    if (!context || !native_command_context_blockpos("position", pos)) {
        return fail_syntax();
    }
    const char *name = native_bag_get_string(context->input_bag, "tileName");
    unsigned char id;
    if (!name || !resolve_block_arg(const_cast<char *>(name), &id)) {
        return fail_unknown_block(name);
    }
    if (native_bag_get_int(context->input_bag, "tileData", &data_value)) {
        if (!command_valid_range(data_value, 0, 15)) {
            return 0;
        }
        data = static_cast<unsigned char>(data_value);
    }
    const char *mode_ = native_bag_get_string(context->input_bag, "oldBlockHandling");
    if (!mode_) {
        mode_ = "replace";
    }
    void *src = native_command_context_block_source();
    if (!command_source_has_block(src, pos)) {
        return fail_command_localized("commands.setblock.outOfWorld");
    }
    if (str_case_eq(mode_, "keep") && !command_block_is_empty(src, pos)) {
        return fail_command_localized("commands.setblock.noChange");
    }
    if (str_case_eq(mode_, "destroy")) {
        command_block_destroy(src, pos, 1);
        if (id == 0) {
            return 1;
        }
    }
    if (!command_block_set(src, pos, id, data)) {
        return fail_command_localized("commands.setblock.noChange");
    }
    return 1;
}
