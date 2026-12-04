#include "command_metadata.h"

namespace command_parser {
namespace {

std::string text(const NativeGstdString &value) {
    const char *bytes;
    u32 length;
    return native_string_view(&value, &bytes, &length) ? std::string(bytes, length) : std::string{};
}

}  // namespace

CommandReference::CommandReference(void *parser, const char *name, unsigned version) {
    NativeGstdString key;
    native_string_construct(&key, name);
    reinterpret_cast<u32 (*)(void *, const NativeGstdString *, unsigned, NativeSharedCommand *)>(
        SEAM_CommandParser_getCommand)(parser, &key, version, &value_);
    native_string_release(&key);
}

CommandReference::~CommandReference() {
    if (value_.control) {
        reinterpret_cast<void (*)(NativeSharedCommand *, u32, u32)>(SEAM_CommandShared_assign)(&value_, 0, 0);
    }
}

std::vector<IntellisenseOverload> get_overloads(void *parser, const char *name, unsigned version) {
    std::vector<IntellisenseOverload> result;
    const CommandReference reference(parser, name, version);
    const auto *command = reference.get();
    if (!command) {
        return result;
    }
    const auto *begin = reinterpret_cast<const NativeSharedCommand *>(command->overloads.begin);
    const auto *end = reinterpret_cast<const NativeSharedCommand *>(command->overloads.end);
    result.reserve((command->overloads.end - command->overloads.begin) / sizeof(*begin));
    for (auto *entry = begin; entry != end; entry++) {
        const auto &source = *reinterpret_cast<const NativeCommandOverload *>(entry->object);
        auto &overload = result.emplace_back();
        overload.version = command->reserved_04;
        overload.command_name = name;
        overload.overload_name = text(source.name);
        overload.token = text(source.token);
        if (overload.token.empty()) {
            overload.token = text(source.cached_token);
        }
        overload.required = source.required_parameter_count;
        const auto *parameters = reinterpret_cast<const NativeCommandParameter *>(source.input.begin);
        const auto *last = reinterpret_cast<const NativeCommandParameter *>(source.input.end);
        overload.input.reserve((source.input.end - source.input.begin) / sizeof(*parameters));
        for (auto *parameter = parameters; parameter != last; parameter++) {
            overload.input.push_back({parameter->type, text(parameter->name), parameter->optional != 0,
                                      parameter->target_main != 0, parameter->target_players_only != 0,
                                      parameter->target_allow_dead_players != 0, text(parameter->enum_name)});
        }
        format_overload(overload, command->flags_14 != 0);
    }
    return result;
}

}  // namespace command_parser
