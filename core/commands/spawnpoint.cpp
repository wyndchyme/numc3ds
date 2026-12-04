#include "../internal.h"
#include "native_command_context.h"
#include "command_origin_access.h"
#include "entity_classification.h"
#include "entity_teleport.h"
#include "native_callbacks.h"
#include "native_property_bag.h"

int cmd_spawnpoint(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    const bool has_target = native_bag_has(context->input_bag, "player");
    void *target = has_target ? native_bag_get_target_entity(context->origin, context->input_bag, "player")
                              : native_command_origin_entity(context->origin);
    if (has_target && !target) {
        native_callback_set_error_result();
        return 0;
    }
    if (!target || !command_entity_is_player(target)) {
        return fail_command_localized("commands.generic.player.notFound");
    }
    const float player_location[3] = {entity_pos(target, 0), entity_pos(target, 1), entity_pos(target, 2)};
    int player_position[3];
    reinterpret_cast<void (*)(int *, const float *)>(SEAM_BlockPos_fromVec3)(player_position, player_location);
    int position[3];
    const bool has_position = native_command_context_blockpos("spawnPos", position);
    reinterpret_cast<PlayerSetRespawnPositionFn>(SEAM_Player_setRespawnPosition)(
        target, has_position ? position : player_position, 1);
    reinterpret_cast<void (*)(void *, int)>(SEAM_Player_setRespawnDimensionId)(target,
                                                                               native_entity_dimension_id(target));
    native_command_context_output_entities("player", &target, 1);
    native_command_context_output_blockpos("spawnPos", has_target && has_position ? position : player_position);
    native_command_context_output_string("format", !has_target    ? "commands.spawnpoint.success.single"
                                                   : has_position ? "commands.spawnpoint.success.multiple.specific"
                                                                  : "commands.spawnpoint.success.multiple.generic");
    return 1;
}
