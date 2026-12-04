#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_region.h"
#include "clone_mutation_service.h"

int cmd_clone(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int begin[3];
    int end[3];
    int destination[3];
    int dlo[3];
    int dhi[3];
    int filter_data = 0;
    unsigned char filter_id = 0;
    CommandRegion region;
    CloneMutationOptions options;
    options.mask = CLONE_MUTATION_REPLACE;
    options.move = 0;
    options.filter_id = 0;
    options.filter_data = 0;
    options.has_filter_data = 0;
    if (!context || !native_command_context_blockpos("begin", begin) || !native_command_context_blockpos("end", end) ||
        !native_command_context_blockpos("destination", destination)) {
        return fail_syntax();
    }
    if (!command_region_from_bounds(begin, end, 32768, &region)) {
        char actual[16], maximum[16];
        unsigned length = 0;
        const char *arguments[2] = {actual, maximum};
        actual[0] = 0;
        append_int(actual, sizeof(actual), &length, region.volume);
        length = 0;
        maximum[0] = 0;
        append_int(maximum, sizeof(maximum), &length, 32768);
        return fail_command_localized_args("commands.clone.tooManyBlocks", arguments, 2);
    }
    void *source = native_command_context_block_source();
    cp(dlo, destination, sizeof(dlo));
    if (!command_region_destination(&region, destination, dhi) || region.minimum[1] < 0 ||
        region.maximum[1] >= command_source_height(source) || dlo[1] < 0 || dhi[1] >= command_source_height(source)) {
        return fail_command_localized("commands.clone.outOfWorld");
    }
    const char *mask = native_bag_get_string(context->input_bag, "maskMode");
    if (!mask) {
        mask = "replace";
    }
    const char *mode = native_bag_get_string(context->input_bag, "cloneMode");
    if (!mode) {
        mode = "normal";
    }
    if (str_case_eq(mask, "masked")) {
        options.mask = CLONE_MUTATION_MASKED;
    } else if (str_case_eq(mask, "filtered")) {
        options.mask = CLONE_MUTATION_FILTERED;
    }
    options.move = str_case_eq(mode, "move");
    const char *filter_name = native_bag_get_string(context->input_bag, "tileName");
    if (options.mask == CLONE_MUTATION_FILTERED) {
        if (!filter_name || !resolve_block_arg(const_cast<char *>(filter_name), &filter_id)) {
            return fail_command_localized("commands.clone.filtered.error");
        }
        options.filter_id = filter_id;
        native_bag_get_int(context->input_bag, "tileData", &filter_data);
        if (!command_valid_range(filter_data, 0, 15)) {
            return 0;
        }
        options.has_filter_data = 1;
        options.filter_data = static_cast<unsigned char>(filter_data);
    }
    if (!str_case_eq(mode, "force") && options.mask == CLONE_MUTATION_REPLACE &&
        boxes_overlap(region.minimum, region.maximum, dlo, dhi)) {
        return fail_command_localized("commands.clone.noOverlap");
    }
    if (!command_source_has_chunks(source, region.minimum, region.maximum) ||
        !command_source_has_chunks(source, dlo, dhi)) {
        return fail_command_localized("commands.clone.outOfWorld");
    }
    int copied;
    copied = command_clone_apply(source, &region, destination, &options, &copied);
    if (copied < 0) {
        return fail_command(command_failed);
    }
    if (!copied) {
        return fail_command_localized("commands.clone.failed");
    }
    native_command_context_output_int("count", copied);
    return 1;
}
