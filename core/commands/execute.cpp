#include "../internal.h"
#include "../game_views.h"
#include "native_callbacks.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "virtual_command_origin.h"
#include "command_origin_access.h"
#include "block_mutation_service.h"
#include "native_output.h"

namespace {

int failed_entity(void *entity) {
    native_command_context_output_entities("failedEntities", &entity, 1);
    native_callback_set_result(native_command_result_at(SEAM_CommandResult_failWithoutFailMessage));
    return 0;
}

}  // namespace

int cmd_execute(void *, void *level, void *game, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    if (!context) {
        return fail_syntax();
    }
    const char *command = native_bag_get_string(context->input_bag, "command");
    if (!command) {
        command = "";
    }
    const bool detect = streq(native_schema_text(context->schema->name), "detect");
    unsigned char detect_id = 0;
    int detect_data = -1;
    if (detect) {
        if (!native_bag_has(context->input_bag, "command")) {
            native_callback_set_error_result();
            return 0;
        }
        const char *detect_block = native_bag_get_string(context->input_bag, "detectBlock");
        if (!resolve_block_arg(detect_block ? detect_block : "", &detect_id)) {
            native_callback_set_result(native_command_result_at(SEAM_CommandResult_allTargetsWillFail));
            return 0;
        }
        native_bag_get_int(context->input_bag, "detectData", &detect_data);
    }
    native_command_context_output_string("command", detect ? "detect" : command);
    void *entity = native_bag_get_target_entity(context->origin, context->input_bag, "origin");
    if (!entity) {
        native_callback_set_error_result();
        return 0;
    }
    const auto *actor = static_cast<const EntityView *>(entity);
    float feet[3] = {actor->position[0], actor->bounds[1], actor->position[2]};
    if (actor->riding && feet[1] < actor->riding->bounds[1]) {
        feet[1] = actor->riding->bounds[1];
    }
    int base[3];
    reinterpret_cast<void (*)(int *, const float *)>(SEAM_BlockPos_fromVec3)(base, feet);
    int position[3];
    if (!native_command_context_blockpos_at("position", base, position)) {
        return failed_entity(entity);
    }
    if (detect) {
        int detect_position[3];
        if (!native_command_context_blockpos_at("detectPos", position, detect_position)) {
            return failed_entity(entity);
        }
        void *source = static_cast<EntityView *>(entity)->region;
        void *origin_source = native_command_origin_block_source(context->origin);
        if (!source || detect_position[1] < 0 || detect_position[1] >= command_source_height(origin_source)) {
            return failed_entity(entity);
        }
        if (command_block_read_id(source, detect_position) != detect_id ||
            (detect_data != -1 && command_block_read_data(source, detect_position) != detect_data)) {
            return failed_entity(entity);
        }
    }
    NativeVirtualCommandOriginScope scope{};
    if (!native_virtual_command_origin_begin(&scope, context->origin, entity, level, position)) {
        native_callback_set_error_result();
        return 0;
    }
    NativeOwnedString name, nested_command(command), request;
    void *origin = native_virtual_command_origin_get(&scope);
    native_command_origin_name(origin, name.out());
    reinterpret_cast<void (*)(void *, const char *, const void *)>(SEAM_gstd_string_concat)(request.out(), "/",
                                                                                            nested_command.get());
    const bool result = native_command_execute_request(game, &origin, request.get());
    scope.origin = origin;
    native_virtual_command_origin_end(&scope);
    if (!result) {
        const char *bytes;
        u32 length;
        if (native_string_view(name.get(), &bytes, &length)) {
            native_command_context_output_strings("failedEntities", &bytes, 1);
        }
        native_callback_set_result(native_command_result_at(SEAM_CommandResult_failWithoutFailMessage));
    }
    return result;
}
