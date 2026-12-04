#include "../native_command_context.h"
#include "../native_property_bag.h"
#include "../command_origin_access.h"
#include "../../internal.h"
#include "../../entity/entity_display_name.h"

constinit static const NativeCommandContext *active_context{};

static int context_block_base(const NativeCommandContext *context, int position[3]) {
    if (!context || !context->origin || !position) {
        return 0;
    }
    return native_command_origin_block_position(context->origin, position);
}

const NativeCommandContext *native_command_context_current() {
    return active_context;
}

const NativeCommandContext *native_command_context_push(const NativeCommandContext *context) {
    const NativeCommandContext *previous = active_context;
    active_context = context;
    return previous;
}

void native_command_context_restore(const NativeCommandContext *previous) {
    active_context = previous;
}

int native_command_context_blockpos(const char *name, int position[3]) {
    int value[3], relative[3], base[3];
    if (!active_context || !active_context->input_bag || !position) {
        return 0;
    }
    if (!native_bag_get_blockpos(active_context->input_bag, name, value, relative)) {
        return 0;
    }
    if ((relative[0] || relative[1] || relative[2]) && !context_block_base(active_context, base)) {
        return 0;
    }
    for (unsigned index = 0; index < 3; index++) {
        long long coordinate = static_cast<long long>(value[index]) + (relative[index] ? base[index] : 0);
        if (coordinate < (-2147483647LL - 1) || coordinate > 2147483647LL) {
            return 0;
        }
        position[index] = static_cast<int>(coordinate);
    }
    return 1;
}

int native_command_context_blockpos_at(const char *name, const int base[3], int position[3]) {
    int value[3], relative[3];
    if (!active_context || !base || !position ||
        !native_bag_get_blockpos(active_context->input_bag, name, value, relative)) {
        return 0;
    }
    for (unsigned axis = 0; axis < 3; axis++) {
        long long coordinate = static_cast<long long>(value[axis]) + (relative[axis] ? base[axis] : 0);
        if (coordinate < (-2147483647LL - 1) || coordinate > 2147483647LL) {
            return 0;
        }
        position[axis] = static_cast<int>(coordinate);
    }
    return 1;
}

int native_command_context_origin_blockpos(int position[3]) {
    return context_block_base(active_context, position);
}

void *native_command_context_block_source() {
    if (!active_context || !active_context->origin) {
        return nullptr;
    }
    return native_command_origin_block_source(active_context->origin);
}

void native_command_context_output_string(const char *name, const char *value) {
    if (active_context) {
        native_bag_set_string(active_context->output_bag, name, value);
    }
}
void native_command_context_output_int(const char *name, int value) {
    if (active_context) {
        native_bag_set_int(active_context->output_bag, name, value);
    }
}
void native_command_context_output_float(const char *name, float value) {
    if (active_context) {
        native_bag_set_float(active_context->output_bag, name, value);
    }
}
void native_command_context_output_bool(const char *name, int value) {
    if (active_context) {
        native_bag_set_bool(active_context->output_bag, name, value);
    }
}
void native_command_context_output_blockpos(const char *name, const int value[3]) {
    if (active_context) {
        native_bag_set_blockpos(active_context->output_bag, name, value);
    }
}
void native_command_context_output_strings(const char *name, const char *const *values, unsigned count) {
    if (active_context) {
        native_bag_append_result_list(active_context->output_bag, name, values, count);
    }
}
void native_command_context_output_entities(const char *name, void *const *entities, unsigned count) {
    if (active_context) {
        native_bag_append_entities(active_context->output_bag, name, entities, count);
    }
}

void native_command_context_output_entity_name(const char *name, void *entity) {
    if (!active_context) {
        return;
    }
    NativeGstdString display_name;
    entity_display_name(&display_name, entity);
    const char *bytes;
    u32 length;
    if (native_string_view(&display_name, &bytes, &length)) {
        native_bag_set_string(active_context->output_bag, name, bytes);
    }
    native_string_release(&display_name);
}
