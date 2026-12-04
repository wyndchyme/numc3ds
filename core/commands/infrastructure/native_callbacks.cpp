#include "native_command_system.h"
#include "../../ui/screens/chat/chat_ui.h"
#include "../native_callbacks.h"
#include "../native_command_context.h"
#include "../native_property_bag.h"
#include "../native_output.h"
#include "../native_registry.h"
#include "../command_origin_access.h"
#include "command_enum_registry.h"
#include "../parser/command_lookup.h"
#include "../../internal.h"

static int callback_manager(void *destination, const void *source, int operation) {
    if (operation == 2 && destination && source) {
        cp(destination, source, sizeof(u32) * 2);
    }
    return 0;
}

int native_enum_callback_available(const NativeSchemaParameter *schema) {
    return command_enum_available(schema) || streq(native_schema_text(schema->enum_name), "commandName");
}

static u32 enum_invoke(void *output, void *storage, void *origin) {
    if (!output || !storage) {
        return 0;
    }
    const auto *captured = static_cast<const u32 *>(storage);
    const auto *schema = reinterpret_cast<const NativeSchemaParameter *>(captured[0]);
    const char *name = native_schema_text(schema->enum_name);
    using ContextEnum = void (*)(void *, void *, void *);
    if (origin && streq(name, "commandName")) {
        command_parser::alphabetical_lookup_native(*static_cast<NativeVector *>(output),
                                                   reinterpret_cast<void *>(captured[1]), origin);
    } else if (origin && streq(name, "gameRuleTypes")) {
        reinterpret_cast<ContextEnum>(SEAM_CommandParser_getGameRuleTypes)(output, storage, origin);
    } else {
        command_enum_build_vector(schema, static_cast<NativeVector *>(output));
    }
    return 0;
}
constinit static void *g_cb_output_bag{};
constinit static u32 g_cb_result{};
constinit static int g_cb_active{};

void *native_callback_current_output_bag() {
    return g_cb_output_bag;
}
u32 native_callback_current_result() {
    return g_cb_result;
}
int native_callback_is_active() {
    return g_cb_active;
}
void native_callback_set_error_result() {
    g_cb_result = native_command_result_at(SEAM_CommandResult_executionFail);
}

void native_callback_set_result(u32 result) {
    g_cb_result = result;
    if (g_cb_active && g_cb_output_bag) {
        native_output_set_status(g_cb_output_bag, native_command_status_code(result), nullptr);
    }
}

u32 native_callback_invoke_handler(void *storage, void *origin, void *input_bag, void *output_bag,
                                   NativeCommandHandlerFn handler) {
    const NativeSchemaOverload *schema = storage ? *static_cast<const NativeSchemaOverload **>(storage) : nullptr;
    NativeCommandContext context;
    native_command_trace('V');
    if (!schema) {
        native_command_trace('v');
        return native_command_result_error();
    }
    if (!origin) {
        native_command_trace('o');
        return native_command_result_error();
    }
    void *level = native_command_origin_level(origin);
    void *player = native_command_origin_entity(origin);
    void *game = s->command_game ? s->command_game : chat_ui_session_game();
    if (!level) {
        native_command_trace('n');
        return native_command_result_error();
    }
    if (!game) {
        native_command_trace('g');
        return native_command_result_error();
    }
    if (!handler) {
        native_command_trace('h');
        return native_command_result_error();
    }
    native_command_trace('K');
    void *saved_output_bag = g_cb_output_bag;
    u32 saved_result = g_cb_result;
    u32 saved_native_callback = g_cb_active;
    g_cb_output_bag = output_bag;
    g_cb_result = native_command_result_success();
    g_cb_active = 1;
    context.origin = origin;
    context.input_bag = input_bag;
    context.output_bag = output_bag;
    context.player = player;
    context.level = level;
    context.game = game;
    context.schema = schema;
    const NativeSchemaParameter *outputs = native_schema_overload_outputs(schema);
    for (unsigned index = 0; index < schema->output_count; index++) {
        if (outputs[index].type == NATIVE_PARAM_RESULT_LIST) {
            native_bag_init_result_list(output_bag, native_schema_text(outputs[index].name));
        }
    }
    const NativeCommandContext *previous_context = native_command_context_push(&context);
    int result = handler(player, level, game, "");
    native_command_context_restore(previous_context);
    native_command_trace(result ? 'L' : 'l');
    if (!result && g_cb_result == native_command_result_success()) {
        native_callback_set_error_result();
    }
    result = g_cb_result;
    g_cb_output_bag = saved_output_bag;
    g_cb_result = saved_result;
    g_cb_active = saved_native_callback;
    native_command_trace('M');
    return static_cast<u32>(result);
}

void native_callback_init(NativeCommandCallback *callback, const NativeSchemaOverload *schema,
                          NativeCommandInvokerFn invoker, void *parser) {
    zero(callback, sizeof(*callback));
    callback->storage[0] = reinterpret_cast<u32>(schema);
    callback->storage[1] = reinterpret_cast<u32>(parser);
    callback->manager = reinterpret_cast<u32>(callback_manager);
    callback->invoker = reinterpret_cast<u32>(invoker);
}

void native_enum_callback_init(NativeCommandCallback *callback, const NativeSchemaParameter *schema, void *parser) {
    zero(callback, sizeof(*callback));
    callback->storage[0] = reinterpret_cast<u32>(schema);
    callback->storage[1] = reinterpret_cast<u32>(parser);
    callback->manager = reinterpret_cast<u32>(callback_manager);
    callback->invoker = reinterpret_cast<u32>(enum_invoke);
}

bool native_command_execute_request(void *game, void **origin, NativeGstdString *command) {
    void *saved_game = s->command_game;
    void *commands = native_registry_commands_for_game(game);
    if (!commands || !native_registry_attach(commands, game)) {
        return false;
    }
    NativeOwnedString error;
    s->command_game = game;
    native_command_trace('Q');
    const u32 result = native_command_execute_original(commands, origin, command, error.get());
    const bool succeeded = static_cast<u8>(result) == 1;
    native_command_trace(succeeded ? 'R' : 'r');
    s->command_game = saved_game;
    return succeeded;
}
