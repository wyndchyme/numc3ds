#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "block_mutation_service.h"

int cmd_testforblock(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int position[3];
    int data = -1;
    if (!context || !native_command_context_blockpos("position", position)) {
        return fail_syntax();
    }
    native_command_context_output_bool("matches", 0);
    const char *name = native_bag_get_string(context->input_bag, "tileName");
    unsigned char id;
    if (!name || !resolve_block_arg(const_cast<char *>(name), &id)) {
        {
            const char *arguments[1] = {name ? name : ""};
            return fail_command_localized_args("commands.setblock.notFound", arguments, 1);
        }
    }
    void *src = native_command_context_block_source();
    if (!command_source_has_block(src, position)) {
        return fail_command_localized("commands.testforblock.outOfWorld");
    }
    native_bag_get_int(context->input_bag, "dataValue", &data);
    const bool has_data = data >= 0;
    native_command_context_output_blockpos("position", position);
    unsigned char actual = command_block_read_id(src, position);
    unsigned char actual_data = command_block_read_data(src, position);
    if (actual != id) {
        char x[16], y[16], z[16], found[128], expected[128];
        unsigned length = 0;
        const char *arguments[5] = {x, y, z, found, expected};
        x[0] = 0;
        append_int(x, sizeof(x), &length, position[0]);
        length = 0;
        y[0] = 0;
        append_int(y, sizeof(y), &length, position[1]);
        length = 0;
        z[0] = 0;
        append_int(z, sizeof(z), &length, position[2]);
        command_block_description_name(actual, actual_data, found, sizeof(found));
        command_block_description_name(id, static_cast<unsigned char>(data), expected, sizeof(expected));
        return fail_command_localized_args("commands.testforblock.failed.tile", arguments, 5);
    }
    if (has_data && actual_data != static_cast<unsigned char>(data)) {
        char x[16], y[16], z[16], found[16], expected[16];
        unsigned length = 0;
        const char *arguments[5] = {x, y, z, found, expected};
        x[0] = 0;
        append_int(x, sizeof(x), &length, position[0]);
        length = 0;
        y[0] = 0;
        append_int(y, sizeof(y), &length, position[1]);
        length = 0;
        z[0] = 0;
        append_int(z, sizeof(z), &length, position[2]);
        length = 0;
        found[0] = 0;
        append_int(found, sizeof(found), &length, actual_data);
        length = 0;
        expected[0] = 0;
        append_int(expected, sizeof(expected), &length, static_cast<unsigned char>(data));
        return fail_command_localized_args("commands.testforblock.failed.data", arguments, 5);
    }
    native_command_context_output_bool("matches", 1);
    return 1;
}
