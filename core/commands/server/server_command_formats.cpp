#include "server_command_formats.h"
#include "../native_result_formatter.h"
#include "../native_property_bag.h"
#include "../../util/native_json.h"
#include <algorithm>
#include <new>

namespace server_commands {
namespace {

struct Condition {
    std::string name;
    unsigned type;
    bool truth;
};
struct Format {
    std::string text, color;
    std::vector<std::string> names;
    std::vector<Condition> conditions;
};

std::string text(void *json) {
    const char *value = native_json_string(json);
    return value ? value : "";
}

void string_init(NativeGstdString &value, const std::string &text) {
    native_string_construct(&value, text.c_str());
    if (!value.handle) {
        throw std::bad_alloc{};
    }
}

template <class T>
T *vector_init(NativeVector &vector, unsigned count) {
    if (!count) {
        return nullptr;
    }
    auto *values =
        static_cast<T *>(reinterpret_cast<void *(*)(u32, u32)>(SEAM_gstd_allocator_allocate)(sizeof(T) * count, 0));
    if (!values) {
        throw std::bad_alloc{};
    }
    zero(values, sizeof(T) * count);
    vector = {reinterpret_cast<u32>(values), reinterpret_cast<u32>(values), reinterpret_cast<u32>(values + count)};
    return values;
}

int condition_manager(void *destination, const void *source, int operation) {
    auto *out = static_cast<NativeCommandCallback *>(destination);
    const auto *in = static_cast<const NativeCommandCallback *>(source);
    if (operation == 2) {
        native_string_construct(reinterpret_cast<NativeGstdString *>(out->storage),
                                reinterpret_cast<const char *>(in->storage[0]));
        out->storage[1] = in->storage[1];
    } else if (operation == 3) {
        native_string_release(reinterpret_cast<NativeGstdString *>(out->storage));
    }
    return 0;
}

u32 condition_invoke(void *storage, void *bag) {
    const auto *value = static_cast<const u32 *>(storage);
    const char *name = reinterpret_cast<const char *>(value[0]);
    if (value[1] & 0x100u) {
        int truth = 0;
        return native_bag_get_bool(bag, name, &truth) && truth;
    }
    return native_bag_value_not_empty(bag, name, static_cast<u8>(value[1])) != 0;
}

bool read_conditions(Format &format, void *json, const std::vector<Parameter> &outputs, bool truth) {
    for (unsigned index = 0; index < native_json_size(json); ++index) {
        const std::string name = text(native_json_index(json, index));
        const auto parameter = std::ranges::find(outputs, name, &Parameter::name);
        if (parameter == outputs.end() || (truth && parameter->type != 7)) {
            return false;
        }
        format.conditions.push_back({name, parameter->type, truth});
    }
    return true;
}

}  // namespace

void load_formats(Overload &overload, void *json) {
    if (!native_json_is_array(json)) {
        return;
    }
    std::vector<Format> loaded;
    for (unsigned index = 0; index < native_json_size(json); ++index) {
        void *entry = native_json_index(json, index);
        if (!native_json_is_object(entry)) {
            continue;
        }
        Format format{text(native_json_member(entry, "format")), text(native_json_member(entry, "color")), {}, {}};
        void *names = native_json_member(entry, "params_to_use");
        bool valid = true;
        for (unsigned name = 0; name < native_json_size(names); ++name) {
            std::string value = text(native_json_index(names, name));
            if (std::ranges::find(overload.output, value, &Parameter::name) == overload.output.end()) {
                valid = false;
                break;
            }
            format.names.push_back(std::move(value));
        }
        void *conditions = native_json_member(entry, "should_show");
        if (valid && read_conditions(format, native_json_member(conditions, "not_empty"), overload.output, false) &&
            read_conditions(format, native_json_member(conditions, "is_true"), overload.output, true)) {
            loaded.push_back(std::move(format));
        }
    }
    NativeCommandFormatString *formats = nullptr;
    if (!native_command_overload_create_formats(overload.native, static_cast<unsigned>(loaded.size()), &formats)) {
        throw std::bad_alloc{};
    }
    for (const auto &source : loaded) {
        auto &format = *formats++;
        string_init(format.format, source.text);
        NativeGstdString color_name{};
        string_init(color_name, source.color.empty() ? "white" : source.color);
        const auto *color = reinterpret_cast<const NativeGstdString *(*)(const NativeGstdString *)>(
            SEAM_ColorFormat_fromString)(&color_name);
        if (color) {
            native_string_construct(&format.color, reinterpret_cast<const char *>(color->handle));
        } else {
            native_string_construct(&format.color, "");
        }
        native_string_release(&color_name);
        auto *names = vector_init<NativeGstdString>(format.parameter_names, static_cast<unsigned>(source.names.size()));
        for (const auto &name : source.names) {
            format.parameter_names.end = reinterpret_cast<u32>(names + 1);
            string_init(*names++, name);
        }
        auto *conditions =
            vector_init<NativeCommandCallback>(format.conditions, static_cast<unsigned>(source.conditions.size()));
        for (const auto &condition : source.conditions) {
            format.conditions.end = reinterpret_cast<u32>(conditions + 1);
            auto &value = *conditions++;
            string_init(*reinterpret_cast<NativeGstdString *>(value.storage), condition.name);
            value.storage[1] = condition.type | (condition.truth ? 0x100u : 0u);
            value.manager = reinterpret_cast<u32>(condition_manager);
            value.invoker = reinterpret_cast<u32>(condition_invoke);
        }
    }
}

}  // namespace server_commands
