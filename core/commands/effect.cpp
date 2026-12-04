#include "../internal.h"
#include "effect_registry.h"
#include "entity_classification.h"
#include "mob_effect_service.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "native_callbacks.h"
#include "native_output.h"
#include "../entity/entity_display_name.h"
#include <bit>

using LevelIsClientSideFn = int (*)(void *level);
using MobUpdateInvisibilityStatusFn = void (*)(void *mob);

static void sync_client_effect_metadata(void *level, void *mob) {
    if (!level || !mob) {
        return;
    }
    if (!reinterpret_cast<LevelIsClientSideFn>(SEAM_Level_isClientSide)(level)) {
        return;
    }
    reinterpret_cast<MobUpdateInvisibilityStatusFn>(SEAM_Mob_updateInvisibilityStatus)(mob);
}

int cmd_effect(void *, void *level, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int seconds = 30;
    int amplifier = 0;
    int hide_particles = 0;
    u32 effect_instance[4];

    if (!context) {
        return fail_syntax();
    }

    void *target = native_bag_get_target_entity(context->origin, context->input_bag, "player");
    if (!target) {
        return fail_command_localized("commands.generic.noTargetMatch");
    }
    const char *effect_name = native_bag_get_string(context->input_bag, "clear");
    if (!effect_name) {
        effect_name = native_bag_get_string(context->input_bag, "effect");
    }
    if (!effect_name) {
        return fail_syntax();
    }

    if (streq(effect_name, "clear")) {
        if (!command_entity_is_mob(target) || !mob_effect_remove_all(target)) {
            NativeOwnedString name;
            entity_display_name(name.out(), target);
            const char *arguments[] = {name.c_str()};
            return fail_command_localized_args("commands.effect.failure.notActive.all", arguments, 1);
        }
        sync_client_effect_metadata(level, target);
        native_command_context_output_entities("player", &target, 1);
        return 1;
    }

    int effect_id = native_effect_id_from_name(effect_name);
    if (effect_id < 0) {
        const char *arguments[1] = {effect_name};
        fail_command_localized_args("commands.effect.notFound", arguments, 1);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }

    native_bag_get_int(context->input_bag, "seconds", &seconds);
    if (seconds < 0) {
        fail_number_too_small(seconds, 0);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }

    native_bag_get_int(context->input_bag, "amplifier", &amplifier);
    if (amplifier < 0) {
        fail_number_too_small(amplifier, 0);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }
    if (amplifier > 255) {
        fail_number_too_big(amplifier, 255);
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
        return 0;
    }

    native_bag_get_bool(context->input_bag, "hideParticles", &hide_particles);
    if (!command_entity_is_mob(target)) {
        return fail_command_localized("commands.generic.noTargetMatch");
    }

    zero(effect_instance, sizeof(effect_instance));
    const int duration = std::bit_cast<int>(static_cast<u32>(seconds) * 20u);
    reinterpret_cast<EffectCtorFn>(SEAM_MobEffectInstance_ctor)(effect_instance, effect_id, duration, amplifier, 0,
                                                                static_cast<unsigned char>(!hide_particles));

    if (seconds < 1) {
        mob_effect_remove(target, effect_id);
    } else {
        reinterpret_cast<AddEffectFn>(SEAM_Mob_addEffect)(target, effect_instance);
    }

    sync_client_effect_metadata(level, target);

    native_command_context_output_string("effect", effect_name);
    native_command_context_output_int("amplifier", amplifier);
    native_command_context_output_entities("player", &target, 1);
    native_command_context_output_int("seconds", seconds);
    return 1;
}
