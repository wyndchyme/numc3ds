#include <atomic>
#include "game_views.h"
#include "profiler_settings.h"
#include "../state.h"

struct ProfilerPreference {
    const char *key;
    std::atomic<int> value;
    int minimum;
    int maximum;
    int step;
};

static ProfilerPreference preferences[PROFILER_SETTING_COUNT] = {
    {"numc3ds_profiler_overlay", PROFILER_OVERLAY_OFF, PROFILER_OVERLAY_OFF, PROFILER_OVERLAY_FULL, 1},
    {"numc3ds_profiler_corner", 0, 0, 3, 1},
    {"numc3ds_profiler_scale", 100, 50, 125, 5},
    {"numc3ds_profiler_opacity", 75, 0, 100, 1},
    {"numc3ds_profiler_frame_graph", 0, 0, 1, 1},
};

static int valid_value(ProfilerSetting setting, int value) {
    const ProfilerPreference *preference = &preferences[setting];
    return value >= preference->minimum && value <= preference->maximum &&
           (value - preference->minimum) % preference->step == 0;
}

int profiler_settings_get(ProfilerSetting setting) {
    return static_cast<unsigned>(setting) < PROFILER_SETTING_COUNT
               ? std::atomic_load_explicit(&preferences[setting].value, std::memory_order_relaxed)
               : 0;
}

int profiler_settings_minimum(ProfilerSetting setting) {
    return static_cast<unsigned>(setting) < PROFILER_SETTING_COUNT ? preferences[setting].minimum : 0;
}

int profiler_settings_maximum(ProfilerSetting setting) {
    return static_cast<unsigned>(setting) < PROFILER_SETTING_COUNT ? preferences[setting].maximum : 0;
}

int profiler_settings_step(ProfilerSetting setting) {
    return static_cast<unsigned>(setting) < PROFILER_SETTING_COUNT ? preferences[setting].step : 1;
}

void profiler_settings_set(ProfilerSetting setting, int value) {
    if (static_cast<unsigned>(setting) >= PROFILER_SETTING_COUNT || !valid_value(setting, value) ||
        value == profiler_settings_get(setting)) {
        return;
    }
    std::atomic_store_explicit(&preferences[setting].value, value, std::memory_order_relaxed);
    void *options = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    if (options) {
        static_cast<OptionsView *>(options)->dirty = 1;
    }
}

void profiler_settings_read_preference(const char *name, const char *value) {
    if (!name || !value || !*value) {
        return;
    }
    for (unsigned setting = 0; setting < PROFILER_SETTING_COUNT; setting++) {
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
        if (valid_value(static_cast<ProfilerSetting>(setting), static_cast<int>(parsed))) {
            std::atomic_store_explicit(&preferences[setting].value, static_cast<int>(parsed),
                                       std::memory_order_relaxed);
        }
        return;
    }
}

void profiler_settings_append_preferences(void *properties) {
    for (unsigned setting = 0; setting < PROFILER_SETTING_COUNT; setting++) {
        char value[12] = {};
        unsigned length = 0;
        append_int(value, sizeof(value), &length, profiler_settings_get(static_cast<ProfilerSetting>(setting)));
        u32 pair[2];
        make_str(&pair[0], preferences[setting].key);
        make_str(&pair[1], value);
        reinterpret_cast<void (*)(void *, void *)>(SEAM_SaveFileStringPairVector_append)(properties, pair);
        drop_str(&pair[1]);
        drop_str(&pair[0]);
    }
}
