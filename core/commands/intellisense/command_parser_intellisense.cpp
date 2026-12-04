#include "command_parser_intellisense.h"
#include "../parser/intellisense_information.h"
#include "../parser/autocomplete_options.h"
#include "../command_origin_clone.h"
#include "../../state.h"
#include "../../../diagnostics/text_log.h"
#include <exception>
#include <new>

namespace {

char *copy_text(const std::string &text) {
    auto *bytes = static_cast<char *>(s->host.heap_alloc(text.size() + 1));
    if (!bytes) {
        throw std::bad_alloc{};
    }
    cp(bytes, text.c_str(), text.size() + 1);
    return bytes;
}

template <class T>
T *allocate(unsigned count) {
    if (!count) {
        return nullptr;
    }
    auto *values = static_cast<T *>(s->host.heap_alloc(count * sizeof(T)));
    if (!values) {
        throw std::bad_alloc{};
    }
    zero(values, count * sizeof(T));
    return values;
}

NativeOwnedCommandOrigin create_origin(const CommandParserIntellisenseOrigin *origin) {
    return origin && origin->parser ? native_command_origin_for_entity(origin->player) : NativeOwnedCommandOrigin{};
}

}  // namespace

void command_parser_get_intellisense_information(const CommandParserIntellisenseOrigin *origin, const char *input,
                                                 u32 cursor, CommandParserIntellisenseInformationResult *result) {
    *result = {};
    try {
        const auto native_origin = create_origin(origin);
        if (!native_origin || !input) {
            return;
        }
        const auto information =
            command_parser::get_intellisense_information(origin->parser, native_origin.get(), input, cursor);
        auto *values = allocate<CommandParserIntellisenseInformation>(information.entries.size());
        result->begin = result->end = values;
        result->capacity = values ? values + information.entries.size() : nullptr;
        for (const auto &entry : information.entries) {
            auto *value = result->end++;
            value->text = copy_text(entry.text);
            value->start = entry.start;
            value->length = entry.length;
        }
        result->valid = information.valid;
    } catch (const std::exception &error) {
        diagnostic_text("NuMC3DS intellisense failed: ", error.what());
        command_parser_intellisense_information_destroy(result);
    }
}

void command_parser_get_auto_complete_options(const CommandParserIntellisenseOrigin *origin, const char *input,
                                              u32 cursor, CommandParserIntellisenseAutoCompleteInformation *result) {
    *result = {};
    try {
        const auto native_origin = create_origin(origin);
        if (!native_origin || !input) {
            return;
        }
        const auto information =
            command_parser::get_auto_complete_options(origin->parser, native_origin.get(), input, cursor);
        auto *values = allocate<CommandParserIntellisenseAutoCompleteOption>(information.entries.size());
        result->begin = result->end = values;
        result->capacity = values ? values + information.entries.size() : nullptr;
        for (const auto &entry : information.entries) {
            auto *value = result->end++;
            value->text = copy_text(entry.text);
            value->replacement = copy_text(entry.replacement.empty() ? entry.text : entry.replacement);
            value->description = copy_text(entry.description);
            value->match_start = entry.match_start;
            value->match_length = entry.match_length;
            value->replacement_start = entry.replacement_start;
        }
        if (information.parameter) {
            auto *value = allocate<NativeCommandParameter>(1);
            result->parameter = value;
            const auto &parameter = *information.parameter;
            value->type = parameter.type;
            value->optional = parameter.optional;
            value->target_main = parameter.main_target;
            value->target_players_only = parameter.players_only;
            value->target_allow_dead_players = parameter.allow_dead_players;
            native_string_construct(&value->name, parameter.name.c_str());
            native_string_construct(&value->enum_name, parameter.enum_name.c_str());
        }
        result->valid = information.valid;
    } catch (const std::exception &error) {
        diagnostic_text("NuMC3DS autocomplete failed: ", error.what());
        command_parser_auto_complete_information_destroy(result);
    }
}

void command_parser_intellisense_information_destroy(CommandParserIntellisenseInformationResult *result) {
    for (auto *value = result->begin; value != result->end; value++) {
        if (value->text) {
            s->host.heap_free(value->text);
        }
    }
    if (result->begin) {
        s->host.heap_free(result->begin);
    }
    *result = {};
}

void command_parser_auto_complete_information_destroy(CommandParserIntellisenseAutoCompleteInformation *result) {
    for (auto *value = result->begin; value != result->end; value++) {
        if (value->text) {
            s->host.heap_free(value->text);
        }
        if (value->replacement) {
            s->host.heap_free(value->replacement);
        }
        if (value->description) {
            s->host.heap_free(value->description);
        }
    }
    if (result->begin) {
        s->host.heap_free(result->begin);
    }
    if (result->parameter) {
        if (result->parameter->name.handle) {
            native_string_release(&result->parameter->name);
        }
        if (result->parameter->enum_name.handle) {
            native_string_release(&result->parameter->enum_name);
        }
        s->host.heap_free(result->parameter);
    }
    *result = {};
}
