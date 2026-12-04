#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_region.h"
#include "native_callbacks.h"
#include "native_output.h"
#include "../eventing/command_block_event.h"

int cmd_fill(void *, void *, void *game, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int from[3];
    int to[3];
    int data_value = 0;
    int replace_data = 0;
    constexpr int changes_per_step = 1000;
    int written = 0;
    int previously_written = 0;
    int has_replace_data = 0;
    int *changed = nullptr;
    unsigned char data = 0;
    unsigned char replace_id = 0;
    CommandRegion region;
    if (!context || !native_command_context_blockpos("from", from) || !native_command_context_blockpos("to", to)) {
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
    const char *mode = native_bag_get_string(context->input_bag, "oldBlockHandling");
    if (!mode) {
        mode = "replace";
    }
    const char *replace_name = native_bag_get_string(context->input_bag, "replaceTileName");
    if (replace_name) {
        if (!resolve_block_arg(const_cast<char *>(replace_name), &replace_id)) {
            return fail_unknown_block(replace_name);
        }
        has_replace_data = native_bag_get_int(context->input_bag, "replaceDataValue", &replace_data);
    }
    if (!command_region_from_bounds(from, to, 32768, &region)) {
        char actual[16], maximum[16];
        unsigned length = 0;
        const char *arguments[2] = {actual, maximum};
        actual[0] = 0;
        append_int(actual, sizeof(actual), &length, region.volume);
        length = 0;
        maximum[0] = 0;
        append_int(maximum, sizeof(maximum), &length, 32768);
        return fail_command_localized_args("commands.fill.tooManyBlocks", arguments, 2);
    }
    void *src = native_command_context_block_source();
    const int height = command_source_height(src);
    if (region.maximum[1] < 0 || region.minimum[1] >= height) {
        return fail_command_localized("commands.fill.outOfWorld");
    }
    int relative[3];
    native_bag_get_blockpos(context->output_bag, "from", region.minimum, relative);
    native_bag_get_blockpos(context->output_bag, "to", region.maximum, relative);
    int cursor[3] = {region.minimum[0], region.minimum[1], region.minimum[2]};
    const bool resuming = native_bag_get_blockpos(context->output_bag, "lastPos", cursor, relative);
    if (resuming) {
        native_bag_get_int(context->output_bag, "lastFilled", &previously_written);
    }
    const int first_y = region.minimum[1] < 0 ? 0 : region.minimum[1];
    if (cursor[1] < first_y) {
        cursor[1] = first_y;
    }
    changed = static_cast<int *>(s->host.heap_alloc(changes_per_step * 3u * sizeof(*changed)));
    if (!changed) {
        return fail_command(command_failed);
    }
    bool incomplete = false;
    long long start_z = static_cast<long long>(cursor[2]) + (resuming ? 1 : 0);
    for (long long x = cursor[0]; x <= region.maximum[0] && !incomplete; x++) {
        for (long long y = cursor[1]; y <= region.maximum[1] && y < height && !incomplete; y++) {
            for (long long z = start_z; z <= region.maximum[2]; z++) {
                int position[3] = {static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)};
                int shell = (position[0] == region.minimum[0] || position[0] == region.maximum[0] ||
                             position[1] == region.minimum[1] || position[1] == region.maximum[1] ||
                             position[2] == region.minimum[2] || position[2] == region.maximum[2]);
                unsigned char old_id = command_block_read_id(src, position);
                if (streq(mode, "replace") && replace_name &&
                    (old_id != replace_id ||
                     (has_replace_data && command_block_read_data(src, position) != replace_data))) {
                    continue;
                }
                if (streq(mode, "keep") && (old_id != 0 || command_block_read_data(src, position) != 0)) {
                    continue;
                }
                if (streq(mode, "outline") && !shell) {
                    continue;
                }
                if (streq(mode, "destroy")) {
                    command_block_destroy(src, position, 1);
                }
                const bool clear_interior = streq(mode, "hollow") && !shell;
                if (command_block_set(src, position, clear_interior ? 0 : id, clear_interior ? 0 : data)) {
                    cp(&changed[written * 3], position, sizeof(position));
                    written++;
                    if (written == changes_per_step) {
                        native_bag_set_blockpos(context->output_bag, "from", region.minimum);
                        native_bag_set_blockpos(context->output_bag, "to", region.maximum);
                        native_bag_set_blockpos(context->output_bag, "lastPos", position);
                        native_bag_set_int(context->output_bag, "lastFilled", previously_written + written);
                        incomplete = true;
                        break;
                    }
                }
            }
            start_z = region.minimum[2];
        }
        cursor[1] = first_y;
    }
    for (int x = 0; x < written; x++) {
        command_block_update_neighbors(src, &changed[x * 3]);
    }
    if (!incomplete && written && game) {
        minecraft_eventing_command_blocks_placed(game, command_block_read_id(src, changed),
                                                 command_block_read_data(src, changed), previously_written + written);
    }
    s->host.heap_free(changed);
    if (incomplete) {
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_executionIncomplete));
        return 0;
    }
    written += previously_written;
    char display_name[1024];
    command_block_description_name(id, data, display_name, sizeof(display_name));
    native_command_context_output_string("blockName", display_name);
    native_command_context_output_int("fillCount", written);
    return 1;
}
