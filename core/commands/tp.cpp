#include "../internal.h"
#include "entity_teleport.h"
#include "entity_rotation.h"
#include "command_feedback.h"
#include "command_origin_access.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "native_callbacks.h"
#include "entity_classification.h"
#include "entity_message_service.h"
#include "../entity/entity_display_name.h"
#include "../game_views.h"
#include "../network/server/server_network_handler.h"

static int tp_rotation_input(const NativeCommandContext *context, const char *name, float *out, int *relative) {
    int integer_value;
    if (native_bag_get_int(context->input_bag, name, &integer_value)) {
        *out = static_cast<float>(integer_value);
        *relative = 0;
        return 1;
    }
    return native_bag_get_rotation(context->input_bag, name, out, relative);
}

int cmd_tp(void *, void *, void *game, const char *) {
    const auto *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    void *selected = native_bag_has(context->input_bag, "victim")
                         ? native_bag_get_target_entity(context->origin, context->input_bag, "victim")
                         : native_command_origin_entity(context->origin);
    if (!selected) {
        native_callback_set_error_result();
        return 0;
    }
    void *victim = server_network_handler_resolve_player(game, selected);
    const auto *parameters = native_schema_overload_parameters(context->schema);
    const bool has_victim =
        parameters[0].type == NATIVE_PARAM_TARGET && streq(native_schema_text(parameters[0].name), "victim");
    NativeOwnedString destination_name;
    char coordinate_text[48];
    const char *destination_label;
    if (parameters[has_victim ? 1 : 0].type == NATIVE_PARAM_BLOCKPOS) {
        int position[3];
        if (!native_command_context_blockpos("destination", position)) {
            return fail_syntax();
        }
        float requested[2]{}, rotation[2];
        int relative[2]{};
        const int provided[] = {
            tp_rotation_input(context, "x-rot", &requested[0], &relative[0]),
            tp_rotation_input(context, "y-rot", &requested[1], &relative[1]),
        };
        const bool legacy_rotation = parameters[context->schema->parameter_count - 1].type == NATIVE_PARAM_INT;
        if (legacy_rotation) {
            command_entity_get_rotation(victim, rotation);
            for (unsigned axis = 0; axis < 2; axis++) {
                if (provided[axis]) {
                    rotation[axis] = requested[axis];
                }
            }
        } else {
            command_entity_resolve_rotation(victim, requested, relative, provided, rotation);
        }
        reinterpret_cast<void (*)(void *, const float *)>(SEAM_Entity_setRot)(victim, rotation);
        if (!native_entity_teleport_to_coordinates(victim, position)) {
            return fail_command(command_failed);
        }
        reinterpret_cast<int (*)(char *, u32, const char *, ...)>(SEAM_gstd_snprintfBuffered)(
            coordinate_text, sizeof(coordinate_text), "%d, %d, %d", position[0], position[1], position[2]);
        destination_label = coordinate_text;
        native_command_context_output_blockpos("destination", position);
    } else {
        NativeCommandTargetSelection destination(context->origin, context->input_bag, "destination");
        const auto matches = destination.matches();
        if (matches.empty() || !matches.front()) {
            return fail_command_localized("commands.generic.noTargetMatch");
        }
        void *target = matches.front();
        if (native_entity_dimension_id(victim) != native_entity_dimension_id(target)) {
            native_callback_set_error_result();
            return 0;
        }
        float rotation[2];
        command_entity_get_rotation(target, rotation);
        reinterpret_cast<void (*)(void *, const float *)>(SEAM_Entity_setRot)(victim, rotation);
        const auto *actor = static_cast<const EntityView *>(target);
        const float position[] = {actor->position[0], actor->bounds[1], actor->position[2]};
        if (!native_entity_teleport(victim, position)) {
            return fail_command(command_failed);
        }
        entity_display_name(destination_name.out(), target);
        destination_label = destination_name.c_str();
        native_command_context_output_string("destination", destination_label);
    }
    if (command_entity_is_player(victim)) {
        void *level = reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getLevel)(victim);
        if (command_feedback_enabled(level)) {
            const char *arguments[] = {destination_label};
            command_entity_display_localizable(victim, "commands.tp.successVictim", arguments, 1);
        }
    }
    native_command_context_output_entities("victim", &selected, 1);
    return 1;
}
