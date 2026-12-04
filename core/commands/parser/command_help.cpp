#include "../help.h"
#include "command_lookup.h"
#include "command_metadata.h"
#include "../native_output.h"
#include "../native_property_bag.h"
#include <algorithm>
#include <exception>

namespace {

constexpr unsigned help_page_size = 7;

void *captured_parser(void *storage) {
    return reinterpret_cast<void *>(static_cast<const u32 *>(storage)[1]);
}

std::vector<std::string> usages(void *parser, const char *name) {
    std::vector<std::string> result;
    for (const auto &overload : command_parser::get_overloads(parser, name)) {
        result.push_back(overload.usage);
    }
    std::ranges::sort(result);
    return result;
}

std::string usage_message(const std::string &usage) {
    struct Strings {
        NativeGstdString key{}, argument{}, result{};
        ~Strings() {
            if (result.handle) {
                native_string_release(&result);
            }
            if (argument.handle) {
                native_string_release(&argument);
            }
            if (key.handle) {
                native_string_release(&key);
            }
        }
    } strings;
    native_string_construct(&strings.key, "commands.generic.usage");
    native_string_construct(&strings.argument, usage.c_str());
    const NativeStringVector arguments{&strings.argument, &strings.argument + 1, &strings.argument + 1};
    reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_Localization_get)(&strings.result, &strings.key,
                                                                                          &arguments);
    const char *bytes;
    u32 length;
    return native_string_view(&strings.result, &bytes, &length) ? std::string(bytes, length) : std::string{};
}

u32 by_name(void *parser, void *input, void *output, unsigned version) {
    const char *name = native_bag_get_string(input, "command");
    const auto information = usages(parser, name ? name : "");
    command_parser::CommandReference reference(parser, name ? name : "");
    const auto *command = reference.get();
    if (information.empty() || !command) {
        return native_command_output_error(output, "commands.generic.notFound");
    }
    std::string usage;
    for (const auto &line : information) {
        if (!usage.empty()) {
            usage += '\n';
        }
        usage += "- " + line;
    }
    if (version == 1) {
        const std::string body = std::string("\xc2\xa7\x32/") + (name ? name : "") + ":\n" + usage_message(usage);
        native_bag_set_string(output, "body", body.c_str());
    } else {
        const std::string title = std::string("\xc2\xa7\x65/") + (name ? name : "") + ':';
        const std::string description =
            std::string("\xc2\xa7\x65%") + reinterpret_cast<const char *>(command->description.handle);
        native_bag_set_string(output, "command", title.c_str());
        native_bag_set_string(output, "description", description.c_str());
        native_bag_set_string(output, "usage", usage.c_str());
    }
    return native_command_result_success();
}

}  // namespace

u32 help_by_name_v1(void *storage, void *, void *input, void *output) {
    try {
        return by_name(captured_parser(storage), input, output, 1);
    } catch (const std::exception &) {
        return native_command_output_error(output, "commands.generic.exception");
    }
}

u32 help_by_name_v2(void *storage, void *, void *input, void *output) {
    try {
        return by_name(captured_parser(storage), input, output, 2);
    } catch (const std::exception &) {
        return native_command_output_error(output, "commands.generic.exception");
    }
}

u32 help_by_page(void *storage, void *origin, void *input, void *output) {
    try {
        void *parser = captured_parser(storage);
        std::vector<std::string> information;
        for (const auto &name : command_parser::alphabetical_lookup(parser, origin)) {
            for (auto &line : usages(parser, name.c_str())) {
                information.push_back(std::move(line));
            }
        }
        const unsigned pages =
            std::max(1u, (static_cast<unsigned>(information.size()) + help_page_size - 1) / help_page_size);
        int page = 1;
        native_bag_get_int(input, "page", &page);
        page = std::clamp(page, 1, static_cast<int>(pages));
        const unsigned start = (page - 1) * help_page_size;
        const unsigned end = std::min(static_cast<unsigned>(information.size()), start + help_page_size);
        std::string body;
        for (unsigned index = start; index < end; index++) {
            if (!body.empty()) {
                body += '\n';
            }
            body += information[index];
        }
        native_bag_set_int(output, "page", page);
        native_bag_set_int(output, "pageCount", pages);
        native_bag_set_string(output, "body", body.c_str());
        return native_command_result_success();
    } catch (const std::exception &) {
        return native_command_output_error(output, "commands.generic.exception");
    }
}
