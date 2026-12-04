#include "command_lookup.h"
#include "../native_types.h"
#include "../server/server_commands.h"
#include "../server/server_command_definitions.h"
#include "../../../diagnostics/text_log.h"
#include <algorithm>
#include <exception>

namespace command_parser {
namespace {

bool origin_has_permissions(void *parser, void *origin, const char *name) {
    NativeGstdString key;
    native_string_construct(&key, name);
    const bool allowed = reinterpret_cast<bool (*)(void *, void *, const NativeGstdString *)>(
        SEAM_CommandParser_originHasPermissions)(parser, origin, &key);
    native_string_release(&key);
    return allowed;
}

void collect_names(const NativeCommandNameMapNode *node, std::vector<std::string> &names) {
    if (!node) {
        return;
    }
    collect_names(node->left, names);
    const char *bytes;
    u32 length;
    if (native_string_view(&node->key, &bytes, &length)) {
        names.emplace_back(bytes, length);
    }
    collect_names(node->right, names);
}

}  // namespace

std::vector<std::string> registered_names(void *parser) {
    std::vector<std::string> names;
    if (const auto *definitions = server_command_definitions(parser)) {
        names.reserve(definitions->aliases.size());
        for (const auto &[name, root] : definitions->aliases) {
            names.push_back(name);
        }
    } else if (!server_commands_active(parser)) {
        const auto *header = *reinterpret_cast<const NativeCommandNameMapNode *const *>(
            static_cast<const u8 *>(parser) + SEAM_CommandParser_commandNameMapHeaderOffset);
        if (header) {
            names.reserve(*reinterpret_cast<const u32 *>(static_cast<const u8 *>(parser) +
                                                         SEAM_CommandParser_commandNameMapCountOffset));
            collect_names(header->parent, names);
        }
    }
    return names;
}

std::vector<std::string> alphabetical_lookup(void *parser, void *origin) {
    auto names = registered_names(parser);
    std::erase_if(names,
                  [=](const std::string &name) { return !origin_has_permissions(parser, origin, name.c_str()); });
    std::ranges::sort(names);
    return names;
}

void alphabetical_lookup_native(NativeVector &out, void *parser, void *origin) noexcept {
    out = {};
    try {
        const auto names = alphabetical_lookup(parser, origin);
        if (names.empty()) {
            return;
        }
        auto *values = static_cast<NativeGstdString *>(reinterpret_cast<void *(*)(u32, u32)>(
            SEAM_gstd_allocator_allocate)(names.size() * sizeof(NativeGstdString), 0));
        if (!values) {
            return;
        }
        out = {reinterpret_cast<u32>(values), reinterpret_cast<u32>(values),
               reinterpret_cast<u32>(values + names.size())};
        for (const auto &name : names) {
            native_string_construct(values++, name.c_str());
            out.end = reinterpret_cast<u32>(values);
        }
    } catch (const std::exception &error) {
        diagnostic_text("NuMC3DS command lookup failed: ", error.what());
    }
}

}  // namespace command_parser
