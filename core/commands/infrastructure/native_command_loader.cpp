#include "../native_command_loader.h"
#include "../native_callbacks.h"
#include "../native_result_formatter.h"
#include "../../internal.h"

using OperatorNewFn = void *(*)(u32);
using VectorAllocateFn = void *(*)(u32, u32);
using RegisterStringEnumFn = void (*)(void *, NativeGstdString *, NativeCommandCallback *);
using SharedAssignFn = void (*)(NativeSharedCommand *, u32, u32);

struct NativeCommandLoaderState {
    NativeSharedCommand *commands;
    unsigned *root_offsets;
    void *parser;
    unsigned command_count;
};

constinit static NativeCommandLoaderState loaded{};

static void *vector_allocate(unsigned bytes) {
    return (reinterpret_cast<VectorAllocateFn>(SEAM_gstd_allocator_allocate))(bytes, 0);
}
static void *object_allocate(unsigned bytes) {
    void *object = reinterpret_cast<OperatorNewFn>(SEAM_operator_new)(bytes);
    if (object) {
        zero(object, bytes);
    }
    return object;
}
static void object_free(void *object) {
    if (object) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(object);
    }
}

static void command_shared_release(NativeSharedCommand *shared) {
    if (shared && shared->control) {
        reinterpret_cast<SharedAssignFn>(SEAM_CommandShared_assign)(shared, 0, 0);
    }
}

static void loader_state_destroy(NativeCommandLoaderState *state) {
    if (!state) {
        return;
    }
    for (unsigned index = 0; state->commands && index < state->command_count; index++) {
        command_shared_release(&state->commands[index]);
    }
    object_free(state->commands);
    object_free(state->root_offsets);
    zero(state, sizeof(*state));
}

static int shared_create(NativeSharedCommand *shared, void *object) {
    if (!shared || !object) {
        return 0;
    }
    shared->object = shared->control = 0;
    void *control = reinterpret_cast<ControlAlloc>(SEAM_ControlAlloc)();
    if (!control) {
        return 0;
    }
    reinterpret_cast<ControlFn>(SEAM_ControlLock)(control);
    if (*(static_cast<u8 *>(control) + 8)) {
        shared->object = reinterpret_cast<u32>(object);
        shared->control = reinterpret_cast<u32>(control);
        reinterpret_cast<ControlFn>(SEAM_ControlReference)(control);
    }
    reinterpret_cast<ControlFn>(SEAM_ControlUnlock)(control);
    return shared->control != 0;
}

static int string_init(NativeGstdString *string, const char *text) {
    u32 scratch = 0;
    if (!string) {
        return 0;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(string, text ? text : "", &scratch);
    return string->handle != 0;
}

static int load_parameter(NativeCommandParameter *destination, const NativeSchemaParameter *source) {
    zero(destination, sizeof(*destination));
    destination->type = source->type;
    destination->optional = native_schema_parameter_optional(source);
    destination->target_main = native_schema_parameter_target_main(source);
    destination->target_players_only = native_schema_parameter_players_only(source);
    destination->target_allow_dead_players = native_schema_parameter_allow_dead_players(source);
    if (!string_init(&destination->name, native_schema_text(source->name))) {
        return 0;
    }
    if (string_init(&destination->enum_name, native_schema_text(source->enum_name))) {
        return 1;
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&destination->name);
    zero(destination, sizeof(*destination));
    return 0;
}

static int load_parameter_vector(NativeVector *vector, const NativeSchemaParameter *source, unsigned count) {
    if (!count) {
        return 1;
    }
    NativeCommandParameter *parameters;
    parameters = static_cast<NativeCommandParameter *>(vector_allocate(sizeof(*parameters) * count));
    if (!parameters) {
        return 0;
    }
    zero(parameters, sizeof(*parameters) * count);
    vector->begin = reinterpret_cast<u32>(parameters);
    vector->end = reinterpret_cast<u32>(parameters);
    vector->capacity = reinterpret_cast<u32>(parameters + count);
    for (unsigned index = 0; index < count; index++) {
        vector->end = reinterpret_cast<u32>(parameters + index + 1);
        if (!load_parameter(&parameters[index], &source[index])) {
            return 0;
        }
    }
    return 1;
}

static int load_overload(NativeSharedCommand *shared, const NativeSchemaOverload *schema) {
    const NativeSchemaParameter *parameters = native_schema_overload_parameters(schema);
    NativeCommandOverload *overload = static_cast<NativeCommandOverload *>(object_allocate(sizeof(*overload)));
    unsigned required = 0;
    if (!overload) {
        return 0;
    }
    if (!shared_create(shared, overload)) {
        object_free(overload);
        return 0;
    }
    if (!string_init(&overload->name, native_schema_text(schema->name)) ||
        !string_init(&overload->token, native_schema_text(schema->token)) ||
        !string_init(&overload->cached_token, "") ||
        !string_init(&overload->step_name, "")) {
        return 0;
    }
    for (unsigned index = 0; index < schema->parameter_count; index++) {
        if (!native_schema_parameter_optional(&parameters[index])) {
            required++;
        }
    }
    overload->required_parameter_count = static_cast<u8>(required);
    overload->output_to_speech =
        static_cast<u8>(native_schema_overload_flag(schema, NATIVE_SCHEMA_OVERLOAD_OUTPUT_SPEECH));
    if (!load_parameter_vector(&overload->input, native_schema_overload_parameters(schema), schema->parameter_count)) {
        return 0;
    }
    if (!load_parameter_vector(&overload->output, native_schema_overload_outputs(schema), schema->output_count)) {
        return 0;
    }
    if (!native_command_overload_set_format_strings(overload, schema)) {
        return 0;
    }
    return 1;
}

static int load_overloads(NativeCommand *command, const NativeSchemaVersion *version) {
    const NativeSchemaOverload *source = native_schema_version_overloads(version);
    if (!version->overload_count) {
        return 0;
    }
    NativeSharedCommand *overloads;
    overloads = static_cast<NativeSharedCommand *>(vector_allocate(sizeof(*overloads) * version->overload_count));
    if (!overloads) {
        return 0;
    }
    zero(overloads, sizeof(*overloads) * version->overload_count);
    command->overloads.begin = reinterpret_cast<u32>(overloads);
    command->overloads.end = reinterpret_cast<u32>(overloads);
    command->overloads.capacity = reinterpret_cast<u32>(overloads + version->overload_count);
    for (unsigned index = 0; index < version->overload_count; index++) {
        command->overloads.end = reinterpret_cast<u32>(overloads + index + 1);
        if (!load_overload(&overloads[index], &source[index])) {
            return 0;
        }
    }
    return 1;
}

static int load_command(NativeSharedCommand *shared, const NativeSchemaRoot *root, const NativeSchemaVersion *version,
                        unsigned version_index) {
    NativeCommand *command = static_cast<NativeCommand *>(object_allocate(sizeof(*command)));
    if (!command) {
        return 0;
    }
    if (!shared_create(shared, command)) {
        object_free(command);
        return 0;
    }
    if (!string_init(&command->name, native_schema_text(root->name)) ||
        !string_init(&command->description, native_schema_text(version->description)) ||
        !string_init(&command->usage, native_schema_text(root->name))) {
        return 0;
    }
    command->reserved_04 = static_cast<u8>(version_index + 1);
    command->flags_14 = 0;
    command->permission = version->permission;
    command->player_origin_policy = 3;
    command->requires_edu = native_schema_version_flag(version, NATIVE_SCHEMA_VERSION_REQUIRES_EDU);
    command->requires_chat_permission = native_schema_version_flag(version, NATIVE_SCHEMA_VERSION_CHAT_PERMISSION);
    command->requires_tell_permission = native_schema_version_flag(version, NATIVE_SCHEMA_VERSION_TELL_PERMISSION);
    command->is_hidden = native_schema_version_flag(version, NATIVE_SCHEMA_VERSION_HIDDEN);
    command->allows_indirect_exec = native_schema_version_flag(version, NATIVE_SCHEMA_VERSION_ALLOWS_INDIRECT);
    return load_overloads(command, version);
}

static int load_commands(void *parser, int *changed) {
    NativeCommandLoaderState next;
    unsigned total_versions = 0;
    if (changed) {
        *changed = 0;
    }
    if (loaded.parser == parser && loaded.commands && loaded.root_offsets) {
        return 1;
    }
    zero(&next, sizeof(next));
    for (unsigned root_index = 0; root_index < native_schema_root_count; root_index++) {
        total_versions += native_schema_roots[root_index].version_count;
    }
    next.root_offsets =
        static_cast<unsigned *>(object_allocate(sizeof(*next.root_offsets) * (native_schema_root_count + 1)));
    next.commands = static_cast<NativeSharedCommand *>(object_allocate(sizeof(*next.commands) * total_versions));
    if (!next.root_offsets || !next.commands) {
        goto failed;
    }
    for (unsigned root_index = 0; root_index < native_schema_root_count; root_index++) {
        const NativeSchemaRoot *root = &native_schema_roots[root_index];
        const NativeSchemaVersion *versions = native_schema_root_versions(root);
        next.root_offsets[root_index] = next.command_count;
        for (unsigned version_index = 0; version_index < root->version_count; version_index++) {
            NativeSharedCommand *command = &next.commands[next.command_count++];
            if (!load_command(command, root, &versions[version_index], version_index)) {
                goto failed;
            }
        }
    }
    next.root_offsets[native_schema_root_count] = next.command_count;
    next.parser = parser;
    loader_state_destroy(&loaded);
    loaded = next;
    if (changed) {
        *changed = 1;
    }
    return 1;
failed:
    loader_state_destroy(&next);
    return 0;
}

static void register_string_enums(void *parser) {
    NativeGstdString name;
    u32 scratch;
    NativeCommandCallback callback;
    for (unsigned root_index = 0; root_index < native_schema_root_count; root_index++) {
        const NativeSchemaRoot *root = &native_schema_roots[root_index];
        for (unsigned version_index = 0; version_index < root->version_count; version_index++) {
            const NativeSchemaVersion *version = &native_schema_root_versions(root)[version_index];
            for (unsigned overload_index = 0; overload_index < version->overload_count; overload_index++) {
                const NativeSchemaOverload *overload = &native_schema_version_overloads(version)[overload_index];
                for (unsigned parameter_index = 0; parameter_index < overload->parameter_count; parameter_index++) {
                    const NativeSchemaParameter *parameter =
                        &native_schema_overload_parameters(overload)[parameter_index];
                    const char *enum_name = native_schema_text(parameter->enum_name);
                    const char *enum_values = native_schema_text(parameter->enum_values);
                    if (parameter->type != NATIVE_PARAM_STRING_ENUM || !enum_name[0] ||
                        (!enum_values[0] && !native_enum_callback_available(parameter))) {
                        continue;
                    }
                    scratch = 0;
                    zero(&name, sizeof(name));
                    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&name, enum_name, &scratch);
                    native_enum_callback_init(&callback, parameter, parser);
                    reinterpret_cast<RegisterStringEnumFn>(SEAM_CommandParser_registerStringEnum)(parser, &name,
                                                                                                  &callback);
                    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&name);
                }
            }
        }
    }
}

int native_command_loader_load(void *parser) {
    int changed = 0;
    if (!parser || !load_commands(parser, &changed)) {
        return 0;
    }
    if (changed) {
        register_string_enums(parser);
    }
    return 1;
}
const NativeSharedCommand *native_command_loader_versions(unsigned root_index) {
    return loaded.commands && loaded.root_offsets && root_index < native_schema_root_count
               ? loaded.commands + loaded.root_offsets[root_index]
               : nullptr;
}
