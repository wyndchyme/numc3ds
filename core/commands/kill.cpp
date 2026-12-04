#include "../internal.h"
#include "command_origin_access.h"
#include "entity_damage_service.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "native_callbacks.h"

int cmd_kill(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    void *target = native_bag_has(context->input_bag, "target")
                       ? native_bag_get_target_entity(context->origin, context->input_bag, "target")
                       : native_command_origin_entity(context->origin);
    if (!command_entity_kill(target)) {
        native_callback_set_error_result();
        return 0;
    }
    native_command_context_output_entities("targetname", &target, 1);
    return 1;
}
