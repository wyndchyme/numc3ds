#include "../internal.h"
#include "native_command_context.h"
#include "command_packets.h"
#include "native_property_bag.h"
#include "entity_classification.h"
int cmd_playsound(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    float vol = 1.0f;
    float pitch = 1.0f;
    float minvol = 0.0f;
    if (!context) {
        return fail_syntax();
    }
    const char *name = native_bag_get_string(context->input_bag, "sound");
    if (!name || !*name) {
        return fail_syntax();
    }
    void *target = native_bag_get_target_entity(context->origin, context->input_bag, "player");
    if (!target) {
        return fail_command_localized("commands.generic.player.notFound");
    }
    native_bag_get_float(context->input_bag, "volume", &vol);
    native_bag_get_float(context->input_bag, "pitch", &pitch);
    native_bag_get_float(context->input_bag, "minimumVolume", &minvol);
    float position[3];
    float listener[3];
    float play_volume = vol;
    if (!command_entity_is_player(target)) {
        return fail_command_localized("commands.generic.player.notFound");
    }
    if (native_bag_has(context->input_bag, "position")) {
        int block_position[3];
        if (!native_command_context_blockpos("position", block_position)) {
            return fail_syntax();
        }
        position[0] = static_cast<float>(block_position[0]);
        position[1] = static_cast<float>(block_position[1]);
        position[2] = static_cast<float>(block_position[2]);
    } else {
        position[0] = entity_pos(target, 0);
        position[1] = entity_pos(target, 1);
        position[2] = entity_pos(target, 2);
    }
    listener[0] = entity_pos(target, 0);
    listener[1] = entity_pos(target, 1);
    listener[2] = entity_pos(target, 2);
    float distance = reinterpret_cast<EntityDistanceToVec3Fn>(SEAM_Entity_distanceToVec3)(target, position);
    float radius = play_volume > 1.0f ? play_volume * 16.0f : 16.0f;
    if (radius < distance) {
        if (minvol <= 0.0f) {
            return 0;
        }
        float dx = position[0] - listener[0];
        float dy = position[1] - listener[1];
        float dz = position[2] - listener[2];
        distance = fast_sqrt(dx * dx + dy * dy + dz * dz);
        if (distance > 0.0f) {
            position[0] = listener[0] + dx / distance + dx / distance;
            position[1] = listener[1] + dy / distance + dy / distance;
            position[2] = listener[2] + dz / distance + dz / distance;
        }
        play_volume = minvol;
    }
    if (!command_packet_play_sound(target, name, position, play_volume, pitch)) {
        return fail_command(command_failed);
    }
    native_command_context_output_string("sound", name);
    native_command_context_output_entities("player", &target, 1);
    return 1;
}
