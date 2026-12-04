#include "command_parser.h"
#include "command_line.h"
#include "command_lookup.h"
#include "command_enums.h"
#include "command_metadata.h"
#include "../native_parser.h"
#include "../native_output.h"
#include "../server/server_commands.h"
#include "../server/client_command_registration.h"
#include "../../seams.h"
#include "../../../diagnostics/text_log.h"
#include <exception>
#include <new>

namespace {

std::string command_name(void *parser, void *origin, const NativeGstdString *message) {
    if (!parser || !origin || !message || !message->handle) {
        return "";
    }
    const auto names = command_parser::alphabetical_lookup(parser, origin);
    const std::string line = reinterpret_cast<const char *>(message->handle);
    const auto matches = command_parser::find_possible_commands(names, line);
    return command_parser::matched_command_name(matches, line);
}

bool origin_has_permissions(void *parser, void *origin, const std::string &name) {
    if (!origin) {
        return false;
    }
    NativeGstdString key{};
    native_string_construct(&key, name.c_str());
    const bool allowed = reinterpret_cast<int (*)(void *, void *, const NativeGstdString *)>(
                             SEAM_CommandParser_originHasPermissions)(parser, origin, &key) != 0;
    native_string_release(&key);
    return allowed;
}

u32 parse(void *parser, void *origin, const NativeGstdString *message, void *json) {
    const auto name = command_name(parser, origin, message);
    if (name.empty()) {
        return native_command_result_not_found();
    }
    const command_parser::CommandReference reference(parser, name.c_str());
    const NativeCommand *command = reference.get();
    if (!command) {
        return native_command_result_not_found();
    }
    if (!origin_has_permissions(parser, origin, name)) {
        return native_command_result_permission();
    }
    std::vector<server_commands::Overload> overloads;
    server_commands::load_native_overloads(*command, overloads);
    server_commands::Definitions enums;
    command_parser::prepare_enums(parser, origin, overloads, enums);
    const char *line = reinterpret_cast<const char *>(message->handle);
    const char *arguments = line + command_parser::argument_start_position(line, name);
    const auto results = server_commands::scope_overloads(enums, overloads, arguments);
    if (results.empty() || results.front().status != 2) {
        return native_command_result_error();
    }
    if (json) {
        server_commands::extract_inputs(parser, *command, name.c_str(), results.front(), json);
    }
    return native_command_result_success();
}

}  // namespace

u32 command_parser_validate(void *parser, void *origin, const NativeGstdString *message) {
    try {
        return parse(parser, origin, message, nullptr);
    } catch (const std::bad_alloc &error) {
        diagnostic_text("NuMC3DS command allocation failed: ", error.what());
        return native_command_result_at(SEAM_CommandResult_executionFail);
    } catch (const std::exception &error) {
        diagnostic_text("NuMC3DS command parse failed: ", error.what());
        return native_command_result_error();
    }
}

void command_parser_name(NativeGstdString *out, void *parser, void *origin, const NativeGstdString *message) {
    if (!out) {
        return;
    }
    try {
        const auto name = command_name(parser, origin, message);
        native_string_construct(out, name.c_str());
    } catch (const std::exception &) {
        native_string_construct(out, "");
    }
}

void command_parser_json(void *parser, void *origin, const NativeGstdString *message, void *json) {
    try {
        parse(parser, origin, message, json);
    } catch (const std::exception &error) {
        diagnostic_text("NuMC3DS command JSON failed: ", error.what());
    }
}
