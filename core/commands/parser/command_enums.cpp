#include "command_enums.h"
#include "../native_schema.h"
#include "../server/server_commands.h"

namespace command_parser {

std::vector<std::string> string_enum_values(void *parser, void *origin, const std::string &enum_name) {
    if (const auto *source = server_command_definitions(parser)) {
        const auto found = source->enums.find(enum_name);
        if (found != source->enums.end()) {
            return found->second;
        }
    }
    struct EnumNode {
        u32 color;
        EnumNode *parent, *left, *right;
        NativeGstdString name;
        NativeCommandCallback callback;
    };
    static_assert(offsetof(EnumNode, callback) == 0x14);
    struct Values {
        NativeVector vector{};
        NativeGstdString name{};
        ~Values() {
            native_string_release(&name);
            for (auto *value = reinterpret_cast<NativeGstdString *>(vector.begin);
                 value != reinterpret_cast<NativeGstdString *>(vector.end); value++) {
                native_string_release(value);
            }
            if (vector.begin) {
                reinterpret_cast<void (*)(void *, u32, int)>(SEAM_gstd_allocator_deallocate)(
                    reinterpret_cast<void *>(vector.begin), (vector.capacity - vector.begin) / sizeof(NativeGstdString),
                    0);
            }
        }
    } values;
    native_string_construct(&values.name, enum_name.c_str());
    auto *header = *reinterpret_cast<EnumNode **>(static_cast<u8 *>(parser) + 0x10);
    auto *node = header ? header->parent : nullptr;
    while (node) {
        const int order = reinterpret_cast<int (*)(const NativeGstdString *, const NativeGstdString *)>(
            SEAM_gstd_string_compare)(&values.name, &node->name);
        if (!order) {
            break;
        }
        node = order < 0 ? node->left : node->right;
    }
    if (!node) {
        return {};
    }
    reinterpret_cast<void (*)(NativeVector *, void *, void *, const NativeGstdString *)>(
        SEAM_CommandParser_getStringEnumValues)(&values.vector, parser, origin, &values.name);
    std::vector<std::string> result;
    result.reserve((values.vector.end - values.vector.begin) / sizeof(NativeGstdString));
    for (auto *value = reinterpret_cast<const NativeGstdString *>(values.vector.begin);
         value != reinterpret_cast<const NativeGstdString *>(values.vector.end); value++) {
        const char *bytes;
        u32 length;
        result.emplace_back(native_string_view(value, &bytes, &length) ? std::string(bytes, length) : std::string{});
    }
    return result;
}

void prepare_enums(void *parser, void *origin, std::span<const server_commands::Overload> overloads,
                   server_commands::Definitions &parsed) {
    for (const auto &overload : overloads) {
        for (const auto &parameter : overload.input) {
            if (parameter.type == NATIVE_PARAM_STRING_ENUM && !parameter.enum_name.empty() &&
                !parsed.enums.contains(parameter.enum_name)) {
                parsed.enums.emplace(parameter.enum_name, string_enum_values(parser, origin, parameter.enum_name));
            }
        }
    }
}

}  // namespace command_parser
