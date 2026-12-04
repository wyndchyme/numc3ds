#include "client_command_registration.h"
#include "../native_command_loader.h"
#include "../native_command_registration.h"
#include <new>

namespace server_commands {
namespace {

std::string text(const NativeGstdString &value) {
    const char *bytes;
    u32 length;
    return native_string_view(&value, &bytes, &length) ? std::string(bytes, length) : std::string{};
}

std::vector<Parameter> parameters(const NativeVector &source) {
    std::vector<Parameter> result;
    const auto *first = reinterpret_cast<const NativeCommandParameter *>(source.begin);
    const auto *last = reinterpret_cast<const NativeCommandParameter *>(source.end);
    result.reserve((source.end - source.begin) / sizeof(*first));
    for (auto *value = first; value != last; value++) {
        result.push_back({text(value->name), text(value->enum_name), value->type, value->optional != 0,
                          value->target_main != 0, value->target_players_only != 0,
                          value->target_allow_dead_players != 0});
    }
    return result;
}

void register_steps(Version &version, const NativeSchemaVersion &schema, void *parser) {
    const auto command_version = reinterpret_cast<const NativeCommand *>(version.native.object)->reserved_04;
    const auto *schemas = native_schema_version_overloads(&schema);
    for (auto &overload : version.overloads) {
        for (unsigned index = 0; index < schema.overload_count; index++) {
            const auto &step_schema = schemas[index];
            const char *name = reinterpret_cast<const char *>(overload.native->name.handle);
            if (!streq(name, native_schema_text(step_schema.name))) {
                continue;
            }
            unsigned count = 0;
            for (unsigned step = 0; step < 3; step++) {
                if (native_command_client_callback(step_schema, step, command_version)) {
                    count = step + 1;
                }
            }
            if (!count) {
                continue;
            }
            auto &callbacks = overload.native->callbacks;
            if (callbacks.begin != callbacks.end) {
                continue;
            }
            auto *values = static_cast<NativeCommandCallback *>(reinterpret_cast<void *(*)(u32, u32)>(
                SEAM_gstd_allocator_allocate)(count * sizeof(NativeCommandCallback), 0));
            if (!values) {
                throw std::bad_alloc{};
            }
            zero(values, count * sizeof(*values));
            for (unsigned step = 0; step < count; step++) {
                if (const auto callback = native_command_client_callback(step_schema, step, command_version)) {
                    native_callback_init(&values[step], &step_schema, callback, parser);
                }
            }
            callbacks = {reinterpret_cast<u32>(values), reinterpret_cast<u32>(values + count),
                         reinterpret_cast<u32>(values + count)};
        }
    }
}

}  // namespace

void load_native_overloads(const NativeCommand &command, std::vector<Overload> &out) {
    const auto *first = reinterpret_cast<const NativeSharedCommand *>(command.overloads.begin);
    const auto *last = reinterpret_cast<const NativeSharedCommand *>(command.overloads.end);
    out.reserve((command.overloads.end - command.overloads.begin) / sizeof(*first));
    for (auto *entry = first; entry != last; entry++) {
        auto &overload = out.emplace_back();
        overload.native = reinterpret_cast<NativeCommandOverload *>(entry->object);
        overload.tokens = text(overload.native->token);
        if (overload.tokens.empty()) {
            overload.tokens = text(overload.native->cached_token);
        }
        overload.required = overload.native->required_parameter_count;
        overload.input = parameters(overload.native->input);
        overload.output = parameters(overload.native->output);
    }
}

bool register_client_commands(Definitions &definitions, void *parser) {
    if (!native_command_loader_load(parser) || !native_command_registration_register(parser)) {
        return false;
    }
    for (unsigned root_index = 0; root_index < native_schema_root_count; root_index++) {
        const auto &root = native_schema_roots[root_index];
        const char *name = native_schema_text(root.name);
        const auto *schemas = native_schema_root_versions(&root);
        const auto *versions = native_command_loader_versions(root_index);
        const auto *latest = reinterpret_cast<const NativeCommand *>(versions[root.version_count - 1].object);
        if (latest->player_origin_policy == 2) {
            std::vector<std::unique_ptr<Version>> clients;
            for (unsigned index = 0; index < root.version_count; index++) {
                auto version = std::make_unique<Version>();
                reinterpret_cast<void (*)(NativeSharedCommand *, u32, u32)>(SEAM_CommandShared_assign)(
                    &version->native, versions[index].control, versions[index].object);
                const auto &command = *reinterpret_cast<const NativeCommand *>(version->native.object);
                load_native_overloads(command, version->overloads);
                clients.push_back(std::move(version));
            }
            definitions.commands[name] = std::move(clients);
            for (unsigned index = 0; index < native_schema_map_entry_count; index++) {
                const auto &entry = native_schema_map_entries[index];
                if (entry.root_index == root_index) {
                    definitions.aliases[native_schema_text(entry.name)] = name;
                }
            }
        } else if (const auto found = definitions.commands.find(name); found != definitions.commands.end()) {
            for (unsigned index = 0; index < found->second.size(); index++) {
                if (index < root.version_count) {
                    register_steps(*found->second[index], schemas[index], parser);
                }
            }
        }
    }
    return true;
}

}  // namespace server_commands
