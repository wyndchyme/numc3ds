#include "autocomplete_options.h"
#include "command_line.h"
#include "command_lookup.h"
#include "command_metadata.h"
#include "command_enums.h"
#include "command_parser.h"
#include "../server/client_command_registration.h"
#include "../../game_views.h"
#include "../../network/protocol/player_list_native.h"
#include <algorithm>
#include <set>

namespace command_parser {
namespace {

void collect_players(void *node, std::vector<std::string> &names) {
    if (!node) {
        return;
    }
    const auto &entry = *static_cast<const NativePlayerListNode *>(node);
    collect_players(entry.node.left, names);
    const char *bytes;
    u32 length;
    if (native_string_view(&entry.entry.name, &bytes, &length)) {
        names.emplace_back(bytes, length);
    }
    collect_players(entry.node.right, names);
}

std::vector<std::string> player_list(void *parser) {
    auto *owner = *reinterpret_cast<void **>(static_cast<u8 *>(parser) + 0x54);
    auto *level = owner ? reinterpret_cast<LevelView *>(
                              reinterpret_cast<void *(*)(void *)>(SEAM_Minecraft_getLevelIfSessionExists)(owner))
                        : nullptr;
    std::vector<std::string> names;
    if (level && level->player_roster) {
        names.reserve(level->player_roster_count);
        const auto *header = static_cast<const NativeTreeNodeView *>(level->player_roster);
        collect_players(header->parent, names);
    }
    std::ranges::sort(names);
    return names;
}

AutoCompleteInformation for_overloads(void *parser, void *origin, const std::string &line, const std::string &name) {
    const CommandReference reference(parser, name.c_str());
    if (!reference.get()) {
        return {};
    }
    std::vector<server_commands::Overload> overloads;
    server_commands::load_native_overloads(*reference.get(), overloads);
    server_commands::Definitions enums;
    prepare_enums(parser, origin, overloads, enums);
    const unsigned start = argument_start_position(line, name);
    const auto scoped = server_commands::scope_overloads(enums, overloads, line.substr(start));
    std::vector<IntellisenseParameter> parameters;
    std::string fragment;
    for (const auto &tested : scoped) {
        const auto &input = tested.overload->input;
        if (input.empty()) {
            continue;
        }
        const unsigned count = tested.extractions.size();
        const unsigned index =
            std::min(tested.remaining.empty() && count ? count - 1 : count, static_cast<unsigned>(input.size()) - 1);
        const auto &parameter = input[index];
        if (parameter.type != 2 && parameter.type != 3 && parameter.type != 6 && parameter.type != 7) {
            continue;
        }
        if (!parameters.empty() && parameters.front().type != parameter.type) {
            return {};
        }
        parameters.push_back({parameter.type, parameter.name, parameter.optional, parameter.main_target,
                              parameter.players_only, parameter.allow_dead_players, parameter.enum_name});
        fragment = index < tested.extractions.size() ? tested.extractions[index].match : tested.remaining;
    }
    std::vector<std::vector<std::string>> enumerations;
    if (!parameters.empty() && parameters.front().type == 3) {
        for (const auto &parameter : parameters) {
            enumerations.push_back(string_enum_values(parser, origin, parameter.enum_name));
        }
    }
    const auto players =
        !parameters.empty() && parameters.front().type == 6 ? player_list(parser) : std::vector<std::string>{};
    return parameter_options(parameters, enumerations, players, fragment, line.size());
}

}  // namespace

AutoCompleteInformation get_auto_complete_options(void *parser, void *origin, const std::string &input,
                                                  unsigned cursor) {
    const std::string line = input.substr(0, std::min(static_cast<std::size_t>(cursor), input.size()));
    const auto names = alphabetical_lookup(parser, origin);
    const auto matches = find_possible_commands(names, line);
    if (matches.names.empty()) {
        return {};
    }
    const auto name = matched_command_name(matches, line);
    const auto canonical = canonical_command_line(line);
    if (!name.empty() && name.size() < canonical.size()) {
        return for_overloads(parser, origin, line, name);
    }
    AutoCompleteInformation result;
    const std::set<std::string> ordered(matches.names.begin(), matches.names.end());
    for (const auto &candidate : ordered) {
        result.entries.push_back({'/' + candidate, "", "", 0, matches.length + 1, 0});
    }
    result.valid = !result.entries.empty();
    return result;
}

}  // namespace command_parser
