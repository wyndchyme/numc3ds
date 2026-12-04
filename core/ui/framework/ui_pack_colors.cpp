#include "ui_pack_colors.h"
#include "resourcepack/conversion/pack_asset_reader.h"
#include "resourcepack/conversion/pack_json.h"
#include "resourcepack/resource_pack_manager_view.h"
#include "resourcepack/server_pack_resources.h"
#include "resourcepack/world_pack_selection.h"
#include "state.h"
#include "ui/components/ui_form_style.h"
#include "util/native_json.h"
#include <array>

namespace {
constexpr unsigned color_count = static_cast<unsigned>(UiPackColor::Count);
constexpr const char *keys[] = {
    "$body_text_color",
    "$dark_body_text_color",
    "$title_text_color",
    "$light_button_default_text_color",
    "$light_button_pressed_text_color",
    "$light_button_locked_text_color",
    "$dark_button_default_text_color",
    "$dark_button_locked_text_color",
};
static_assert(sizeof(keys) / sizeof(keys[0]) == color_count);
constexpr std::array defaults{
    Color{76.f / 255.f, 76.f / 255.f, 76.f / 255.f, 1},
    Color{1, 1, 1, 1},
    Color{0.3f, 0.3f, 0.3f, 1},
    Color{76.f / 255.f, 76.f / 255.f, 76.f / 255.f, 1},
    Color{76.f / 255.f, 76.f / 255.f, 76.f / 255.f, 1},
    Color{0.55f, 0.55f, 0.55f, 1},
    Color{1, 1, 1, 1},
    Color{1, 1, 1, 0.5f},
};
static_assert(defaults.size() == color_count);
constinit auto colors = defaults;
constinit Color shadow_color{};
constinit bool shadow_override{};

class ColorVariables {
   public:
    explicit ColorVariables(void *pack) {
        u32 length{};
        constexpr const char *path = "ui/_global_variables.json";
        int result = server_pack_resources_contains(pack) ? server_pack_resources_read(pack, path, &bytes_, &length)
                                                          : pack_asset_read_native(pack, path, &bytes_, &length);
        parsed_ = result == 1 && pack_json_parse(bytes_, length, &value_);
    }
    ~ColorVariables() {
        if (parsed_) {
            pack_json_release(&value_);
        }
        if (bytes_) {
            s->host.heap_free(bytes_);
        }
    }
    ColorVariables(const ColorVariables &) = delete;
    ColorVariables &operator=(const ColorVariables &) = delete;

    void *member(const char *name) {
        return parsed_ ? pack_json_member(&value_, name) : nullptr;
    }

   private:
    u8 *bytes_{};
    NativeJsonValue value_{};
    bool parsed_{};
};

bool read_color(void *value, Color &color) {
    if (!native_json_is_array(value)) {
        return false;
    }
    u32 count = pack_json_size(value);
    if (count != 3 && count != 4) {
        return false;
    }
    float channels[4]{0, 0, 0, 1};
    for (u32 i = 0; i < count; i++) {
        void *channel = pack_json_index(value, i);
        if (!native_json_value_is_int(channel) && !native_json_value_is_uint(channel) &&
            !native_json_value_is_double(channel)) {
            return false;
        }
        double number = native_json_value_as_double(channel);
        if (!(number >= 0 && number <= 1)) {
            return false;
        }
        channels[i] = static_cast<float>(number);
    }
    color = Color{channels[0], channels[1], channels[2], channels[3]};
    return true;
}
}  // namespace

const Color *ui_pack_color(UiPackColor role) {
    return &colors[static_cast<unsigned>(role)];
}

const Color *ui_pack_shadow_color() {
    return shadow_override ? &shadow_color : nullptr;
}

void ui_pack_colors_reload(void *manager) {
    if (!manager) {
        return;
    }
    auto next = defaults;
    bool resolved[color_count]{};
    Color next_shadow{};
    bool shadow_resolved{};
    const WorldPackStackEntry *entries{};
    u32 count = world_pack_stack_entries(resource_pack_manager_view(manager)->merged_stack, &entries);
    for (u32 i = 0; i < count; i++) {
        ColorVariables variables(entries[i].pack);
        if (!shadow_resolved) {
            shadow_resolved = read_color(variables.member("$text_shadow_color"), next_shadow);
        }
        for (unsigned role = 0; role < color_count; role++) {
            if (!resolved[role]) {
                resolved[role] = read_color(variables.member(keys[role]), next[role]);
            }
        }
    }
    colors = next;
    shadow_color = next_shadow;
    shadow_override = shadow_resolved;
    ui_form_pack_colors_reload();
}
