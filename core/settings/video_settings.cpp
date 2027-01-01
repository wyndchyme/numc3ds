#include <atomic>
#include "game_views.h"
#include "video_settings.h"
#include "../render/video_render_settings.h"
#include "../state.h"
#include "../util/console_model.h"

struct VideoPreference {
    const char *key;
    std::atomic<int> value;
    int minimum;
    int maximum;
};

static VideoPreference preferences[VIDEO_SETTING_COUNT] = {
    {"gfx_clouds", VIDEO_FANCY, VIDEO_OFF, VIDEO_FANCY},
    {"gfx_fast_structure_search", 1, 0, 1},
    {"gfx_smooth_lighting", 1, 0, 1},
    {"gfx_png_skins", 1, 0, 1},
    {"gfx_mipmap_levels", VIDEO_MAX_MIPMAP_LEVEL, 0, VIDEO_MAX_MIPMAP_LEVEL},
    {"gfx_fast_mob_setup", 1, 0, 1},
    {"gfx_particle_render_distance", 64, 16, 128},
    {"gfx_weather_effects", VIDEO_FANCY, VIDEO_OFF, VIDEO_FANCY},
    {"gfx_fast_map_saving", 1, 0, 1},
    {"gfx_particles", VIDEO_FANCY, VIDEO_OFF, VIDEO_FANCY},
    {"gfx_dynamic_lights", 1, 0, 1},
    {"gfx_entity_render_distance", VIDEO_ENTITY_DISTANCE_UNLIMITED, 16, VIDEO_ENTITY_DISTANCE_UNLIMITED},
    {"gfx_skip_leave_writes", 1, 0, 1},
    {"gfx_chat_size", VIDEO_CHAT_REGULAR, VIDEO_CHAT_SMALL, VIDEO_CHAT_REGULAR},
    {"gfx_3d_dropped_items", 1, 0, 1},
    {"gfx_keep_loot_tables", 1, 0, 1},
    {"gfx_gui_layout", VIDEO_GUI_NUMC3DS, VIDEO_GUI_NUMC3DS, VIDEO_GUI_CLASSIC},
    {"gfx_fast_chunk_drawing", 1, 0, 1},
    {"gfx_leaf_face_culling", 1, 0, 1},
    {"gfx_fast_world_exit", 1, 0, 1},
    {"gfx_memory_guard", 1, 0, 1},
    {"autosave_interval", 3, 0, 5},
    {"gfx_framerate_limit", VIDEO_FRAMERATE_60, VIDEO_FRAMERATE_20, VIDEO_FRAMERATE_60},
    {"gfx_solid_far_leaves", 1, 0, 1},
};

void video_settings_apply_console_defaults() {
    if (console_is_old3ds()) {
        preferences[VIDEO_ENTITY_DISTANCE].value = 32;
    }
}

int video_settings_get(VideoSetting setting) {
    return static_cast<unsigned>(setting) < VIDEO_SETTING_COUNT
               ? std::atomic_load_explicit(&preferences[setting].value, std::memory_order_relaxed)
               : 0;
}

static int valid_value(VideoSetting setting, int value) {
    const VideoPreference *preference = &preferences[setting];
    return value >= preference->minimum && value <= preference->maximum &&
           ((setting != VIDEO_PARTICLE_DISTANCE && setting != VIDEO_ENTITY_DISTANCE) || value % 16 == 0);
}

void video_settings_set(VideoSetting setting, int value) {
    if (static_cast<unsigned>(setting) >= VIDEO_SETTING_COUNT || !valid_value(setting, value) ||
        value == video_settings_get(setting)) {
        return;
    }
    std::atomic_store_explicit(&preferences[setting].value, value, std::memory_order_relaxed);
    video_render_settings_changed(setting);
    void *options = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    if (options) {
        static_cast<OptionsView *>(options)->dirty = 1;
    }
}

void video_settings_read_preference(const char *name, const char *value) {
    if (!name || !value || !*value) {
        return;
    }
    for (unsigned setting = 0; setting < VIDEO_SETTING_COUNT; setting++) {
        if (!streq(name, preferences[setting].key)) {
            continue;
        }
        unsigned parsed = 0;
        for (unsigned index = 0; value[index]; index++) {
            if (index >= 3 || value[index] < '0' || value[index] > '9') {
                return;
            }
            parsed = parsed * 10 + static_cast<unsigned>(value[index] - '0');
        }
        if (valid_value(static_cast<VideoSetting>(setting), static_cast<int>(parsed))) {
            std::atomic_store_explicit(&preferences[setting].value, static_cast<int>(parsed),
                                       std::memory_order_relaxed);
        }
        return;
    }
}

void video_settings_append_preferences(void *properties) {
    for (unsigned setting = 0; setting < VIDEO_SETTING_COUNT; setting++) {
        char value[12] = {};
        unsigned length = 0;
        append_int(value, sizeof(value), &length, video_settings_get(static_cast<VideoSetting>(setting)));
        u32 pair[2];
        make_str(&pair[0], preferences[setting].key);
        make_str(&pair[1], value);
        reinterpret_cast<void (*)(void *, void *)>(SEAM_SaveFileStringPairVector_append)(properties, pair);
        drop_str(&pair[1]);
        drop_str(&pair[0]);
    }
}
