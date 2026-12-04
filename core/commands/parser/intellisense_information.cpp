#include "intellisense_information.h"
#include "command_line.h"
#include "command_lookup.h"
#include "command_metadata.h"
#include "command_enums.h"
#include "command_parser.h"
#include "../server/client_command_registration.h"
#include <algorithm>

namespace command_parser {
namespace {

IntellisenseInformationResult for_command_name(const CommandMatch &matches) {
    IntellisenseInformationResult result{true, {}};
    result.entries.reserve(matches.names.size());
    for (const auto &name : matches.names) {
        result.entries.push_back({'/' + name, 0, matches.length + 1});
    }
    std::ranges::sort(result.entries, {}, &IntellisenseInformation::text);
    return result;
}

IntellisenseInformationResult for_overloads(void *parser, void *origin, const std::string &input,
                                            const std::string &name, unsigned argument_start, unsigned cursor) {
    auto metadata = get_overloads(parser, name.c_str());
    IntellisenseInformationResult result{true, {}};
    if (argument_start >= cursor) {
        for (const auto &overload : metadata) {
            result.entries.push_back({overload.usage, 0, 0});
        }
    } else {
        const CommandReference reference(parser, name.c_str());
        if (!reference.get()) {
            return {};
        }
        std::vector<server_commands::Overload> overloads;
        server_commands::load_native_overloads(*reference.get(), overloads);
        server_commands::Definitions enums;
        prepare_enums(parser, origin, overloads, enums);
        const auto scoped = server_commands::scope_overloads(enums, overloads, input.substr(argument_start));
        if (scoped.empty()) {
            return {};
        }
        const auto tokens = argument_token_positions(input.substr(argument_start), argument_start);
        for (const auto &tested : scoped) {
            const auto found =
                std::ranges::find(metadata, reinterpret_cast<const char *>(tested.overload->native->name.handle),
                                  &IntellisenseOverload::overload_name);
            if (found == metadata.end()) {
                continue;
            }
            const auto &overload = *found;
            const unsigned count = tested.extractions.size() + !tested.remaining.empty();
            const unsigned index = std::min(count - 1, static_cast<unsigned>(overload.input.size()) - 1);
            unsigned start = 0;
            unsigned length = 0;
            if (tokens.size() >= index && overload.parameter_positions.size() >= index &&
                index < overload.parameter_positions.size()) {
                start = static_cast<unsigned>(overload.parameter_positions[index]);
                const unsigned end = index + 1 < overload.parameter_positions.size()
                                         ? static_cast<unsigned>(overload.parameter_positions[index + 1])
                                         : static_cast<unsigned>(overload.usage.size());
                length = end - start;
            }
            result.entries.push_back({overload.usage, start, length});
        }
    }
    std::ranges::sort(result.entries, {}, &IntellisenseInformation::text);
    return result;
}

}  // namespace

IntellisenseInformationResult get_intellisense_information(void *parser, void *origin, const std::string &input,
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
        return for_overloads(parser, origin, line, name, argument_start_position(line, name), line.size());
    }
    return for_command_name(matches);
}

}  // namespace command_parser
