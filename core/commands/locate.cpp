#include "../internal.h"
#include "native_command_context.h"
#include "locate_feature.h"
#include "native_property_bag.h"

static int block_coordinate(float value) {
    int result = static_cast<int>(value);
    if (value < 0.0f && static_cast<float>(result) != value) {
        result--;
    }
    return result;
}

int cmd_locate(void *player, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int origin[3], destination[3];
    if (!context || !context->input_bag) {
        return fail_syntax();
    }
    const char *feature = native_bag_get_string(context->input_bag, "feature");
    if (!feature || !feature[0]) {
        return fail_syntax();
    }
    if (!native_command_context_origin_blockpos(origin)) {
        if (!player) {
            return fail_command_localized("commands.locate.fail.noplayer");
        }
        origin[0] = block_coordinate(entity_pos(player, 0));
        origin[1] = block_coordinate(entity_pos(player, 1));
        origin[2] = block_coordinate(entity_pos(player, 2));
    }
    void *source = native_command_context_block_source();
    if (!locate_feature_find(source, level, origin, feature, destination)) {
        return fail_command_localized("commands.locate.fail.nostructurefound");
    }
    NativeOwnedString feature_name;
    NativeOwnedString requested(feature);
    reinterpret_cast<void (*)(void *, const char *, const void *)>(SEAM_gstd_string_concat)(
        feature_name.out(), "%feature.", requested.get());
    native_command_context_output_string("feature", feature_name.c_str());
    native_command_context_output_blockpos("destination", destination);
    return 1;
}
