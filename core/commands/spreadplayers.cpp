#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "spread_players_service.h"
#include "command_csv.h"
#include "../entity/entity_display_name.h"

static void float_text(char *out, unsigned capacity, const char *format, float value) {
    reinterpret_cast<int (*)(char *, u32, const char *, ...)>(SEAM_gstd_snprintfBuffered)(out, capacity, format,
                                                                                          static_cast<double>(value));
}

static int spread_distance_error(float value, float bound) {
    char number[24], minimum[24];
    float_text(number, sizeof(number), "%g", value);
    float_text(minimum, sizeof(minimum), "%g", bound);
    const char *arguments[] = {number, minimum};
    return fail_command_localized_args("commands.generic.num.tooSmall", arguments, 2);
}

int cmd_spreadplayers(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    SpreadPlayersResult result{};
    if (!context) {
        return fail_syntax();
    }
    float cx;
    float cz;
    float spread_distance;
    float max_range;
    int origin[3], relative_x, relative_z;
    if (!native_command_context_origin_blockpos(origin) ||
        !native_bag_get_rotation(context->input_bag, "x", &cx, &relative_x) ||
        !native_bag_get_rotation(context->input_bag, "z", &cz, &relative_z) ||
        !native_bag_get_float(context->input_bag, "spreadDistance", &spread_distance) ||
        !native_bag_get_float(context->input_bag, "maxRange", &max_range)) {
        return fail_syntax();
    }
    if (relative_x) {
        cx += origin[0];
    }
    if (relative_z) {
        cz += origin[2];
    }
    if (spread_distance < 0.0f) {
        return spread_distance_error(spread_distance, 0.0f);
    }
    if (max_range < spread_distance + 1.0f) {
        return spread_distance_error(max_range, spread_distance + 1.0f);
    }
    NativeCommandTargetSelection selected(context->origin, context->input_bag, "victim");
    const auto targets = selected.matches();
    if (targets.empty()) {
        return fail_command_localized("commands.generic.noTargetMatch");
    }
    NativeOwnedString victims, name;
    for (void *target : targets) {
        entity_display_name(name.out(), target);
        command_append_csv(*victims.get(), *name.get());
    }
    native_command_context_output_string("victims", victims.c_str());
    void *src = native_command_context_block_source();
    if (!src) {
        return fail_command(command_failed);
    }
    if (!command_spread_players(src, targets, cx, cz, spread_distance, max_range, &result)) {
        char count[16], x[24], z[24], distance[64];
        unsigned length = 0;
        const char *arguments[4] = {count, x, z, distance};
        count[0] = 0;
        append_int(count, sizeof(count), &length, static_cast<int>(targets.size()));
        float_text(x, sizeof(x), "%g", cx);
        float_text(z, sizeof(z), "%g", cz);
        float_text(distance, sizeof(distance), "%.2f", result.minimum_distance);
        return fail_command_localized_args("commands.spreadplayers.failure.players", arguments, 4);
    }
    native_command_context_output_int("count", static_cast<int>(targets.size()));
    native_command_context_output_float("x", cx);
    native_command_context_output_float("z", cz);
    return 1;
}
