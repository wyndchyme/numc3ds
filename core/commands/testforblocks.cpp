#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_region.h"
#include "block_entity_transfer.h"

int cmd_testforblocks(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int begin[3];
    int end[3];
    int destination[3];
    int destination_maximum[3];
    int compared = 0;
    CommandRegion region;
    if (!context || !native_command_context_blockpos("begin", begin) || !native_command_context_blockpos("end", end) ||
        !native_command_context_blockpos("destination", destination)) {
        return fail_syntax();
    }
    void *src = native_command_context_block_source();
    if (!src) {
        return fail_command_localized("commands.compare.outOfWorld");
    }
    int maximum_blocks = command_source_height(src) * 2048;
    if (!command_region_from_bounds(begin, end, maximum_blocks, &region)) {
        char actual[16], maximum[16];
        unsigned length = 0;
        const char *arguments[2] = {actual, maximum};
        actual[0] = 0;
        append_int(actual, sizeof(actual), &length, region.volume);
        length = 0;
        maximum[0] = 0;
        append_int(maximum, sizeof(maximum), &length, maximum_blocks);
        return fail_command_localized_args("commands.compare.tooManyBlocks", arguments, 2);
    }
    if (!command_region_destination(&region, destination, destination_maximum) || region.minimum[1] < 0 ||
        region.maximum[1] >= command_source_height(src) || destination[1] < 0 ||
        destination_maximum[1] >= command_source_height(src) || !command_source_has_block(src, begin) ||
        !command_source_has_block(src, end) || !command_source_has_block(src, destination)) {
        return fail_command_localized("commands.compare.outOfWorld");
    }
    const char *mode = native_bag_get_string(context->input_bag, "mode");
    if (!mode) {
        mode = "all";
    }
    for (int x = 0; x <= region.maximum[0] - region.minimum[0]; x++) {
        for (int y = 0; y <= region.maximum[1] - region.minimum[1]; y++) {
            for (int z = 0; z <= region.maximum[2] - region.minimum[2]; z++) {
                int source[3] = {region.minimum[0] + x, region.minimum[1] + y, region.minimum[2] + z};
                int target[3] = {destination[0] + x, destination[1] + y, destination[2] + z};
                unsigned char source_id = command_block_read_id(src, source),
                              target_id = command_block_read_id(src, target);
                if (streq(mode, "masked") && source_id == 0) {
                    continue;
                }
                if (source_id != target_id ||
                    command_block_read_data(src, source) != command_block_read_data(src, target) ||
                    !block_entity_contents_equal(src, source, target)) {
                    return fail_command_localized("commands.compare.failed");
                }
                compared++;
            }
        }
    }
    native_command_context_output_int("compareCount", compared);
    native_command_context_output_bool("matches", 1);
    return 1;
}
