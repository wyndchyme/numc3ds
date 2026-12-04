#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "native_callbacks.h"
int cmd_testfor(void *, void *, void *, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    void *victim = native_bag_get_target_entity(context->origin, context->input_bag, "victim");
    if (!victim) {
        native_callback_set_error_result();
        return 0;
    }
    native_command_context_output_entities("victim", &victim, 1);
    return 1;
}
