#include <atomic>
#include "game_views.h"
#include "old3ds_camera_settings.h"
#include "../state.h"
#include "../util/console_model.h"

struct SettingSpec {
    const char *name;
    const char *key;
    unsigned short minimum;
    unsigned short maximum;
    unsigned short step;
    unsigned short initial;
};

static const SettingSpec specs[CAMERA_SETTING_COUNT] = {
    {"Horizontal gain", "look_x", 25, 200, 25, 100},
    {"Vertical gain", "look_y", 25, 200, 25, 100},
    {"Camera modifier", "modifier_toggle", 0, 1, 1, 0},
    {"Camera response", "curve", 0, CAMERA_CURVE_COUNT - 1, 1, CAMERA_CURVE_LINEAR},
    {"Outer-stick acceleration", "acceleration", 0, 100, 10, 0},
};

static const char *const mode_names[CAMERA_MODE_COUNT] = {"L + Circle Pad", "Circle Pad Pro", "Touchpad",
                                                          "ABXY camera"};
static const char *const mode_keys[CAMERA_MODE_COUNT] = {"l_circle_pad", "circle_pad_pro", "touchpad", "abxy"};

enum { SHARED_SETTING_COUNT = CAMERA_SETTING_COUNT - CAMERA_MODE_SETTING_COUNT, KEY_CAPACITY = 64 };

static const char mode_preference_key[] = "o3ds_camera_mode";

/* the mode is read from the accessory worker thread */
constinit static struct {
    int ready;
    std::atomic<int> mode;
    unsigned short per_mode[CAMERA_MODE_COUNT][CAMERA_MODE_SETTING_COUNT];
    unsigned short shared[SHARED_SETTING_COUNT];
} config{};

static void reset_mode_settings(unsigned mode) {
    for (unsigned setting = 0; setting < CAMERA_MODE_SETTING_COUNT; setting++) {
        config.per_mode[mode][setting] = specs[setting].initial;
    }
}

static void ensure_defaults() {
    if (config.ready) {
        return;
    }
    for (unsigned mode = 0; mode < CAMERA_MODE_COUNT; mode++) {
        reset_mode_settings(mode);
    }
    for (unsigned setting = 0; setting < SHARED_SETTING_COUNT; setting++) {
        config.shared[setting] = specs[CAMERA_MODE_SETTING_COUNT + setting].initial;
    }
    config.mode = CAMERA_MODE_L_CIRCLE_PAD;
    config.ready = 1;
}

static void mark_options_dirty() {
    void *options = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    if (options) {
        static_cast<OptionsView *>(options)->dirty = 1;
    }
}

static unsigned short *storage(unsigned mode, CameraSetting setting) {
    return setting < CAMERA_MODE_SETTING_COUNT ? &config.per_mode[mode][setting]
                                               : &config.shared[setting - CAMERA_MODE_SETTING_COUNT];
}

static int valid_value(CameraSetting setting, int value) {
    return value >= specs[setting].minimum && value <= specs[setting].maximum;
}

CameraMode old3ds_camera_mode() {
    ensure_defaults();
    return static_cast<CameraMode>(std::atomic_load_explicit(&config.mode, std::memory_order_relaxed));
}

void old3ds_camera_set_mode(CameraMode mode) {
    ensure_defaults();
    if (static_cast<unsigned>(mode) >= CAMERA_MODE_COUNT || mode == old3ds_camera_mode()) {
        return;
    }
    std::atomic_store_explicit(&config.mode, static_cast<int>(mode), std::memory_order_relaxed);
    mark_options_dirty();
}

const char *old3ds_camera_mode_name(CameraMode mode) {
    return static_cast<unsigned>(mode) < CAMERA_MODE_COUNT ? mode_names[mode] : "Invalid";
}

const char *old3ds_camera_setting_name(CameraSetting setting) {
    return static_cast<unsigned>(setting) < CAMERA_SETTING_COUNT ? specs[setting].name : "Invalid";
}

int old3ds_camera_setting(CameraSetting setting) {
    if (static_cast<unsigned>(setting) >= CAMERA_SETTING_COUNT) {
        return 0;
    }
    ensure_defaults();
    return *storage(static_cast<unsigned>(old3ds_camera_mode()), setting);
}

int old3ds_camera_set_setting(CameraSetting setting, int value) {
    if (static_cast<unsigned>(setting) >= CAMERA_SETTING_COUNT || !valid_value(setting, value)) {
        return 0;
    }
    ensure_defaults();
    unsigned short *destination = storage(static_cast<unsigned>(old3ds_camera_mode()), setting);
    if (*destination != value) {
        *destination = static_cast<unsigned short>(value);
        mark_options_dirty();
    }
    return 1;
}

void old3ds_camera_cycle_setting(CameraSetting setting) {
    if (static_cast<unsigned>(setting) >= CAMERA_SETTING_COUNT) {
        return;
    }
    int next = old3ds_camera_setting(setting) + specs[setting].step;
    old3ds_camera_set_setting(setting, next > specs[setting].maximum ? specs[setting].minimum : next);
}

void old3ds_camera_reset_mode() {
    ensure_defaults();
    reset_mode_settings(static_cast<unsigned>(old3ds_camera_mode()));
    mark_options_dirty();
}

static int parse_value(const char *text, int *value) {
    unsigned parsed = 0;
    if (!*text) {
        return 0;
    }
    for (unsigned index = 0; text[index]; index++) {
        if (index >= 3 || text[index] < '0' || text[index] > '9') {
            return 0;
        }
        parsed = parsed * 10 + static_cast<unsigned>(text[index] - '0');
    }
    *value = static_cast<int>(parsed);
    return 1;
}

static void mode_setting_key(char *out, unsigned mode, CameraSetting setting) {
    unsigned length = 0;
    out[0] = 0;
    append(out, KEY_CAPACITY, &length, "o3ds_camera_");
    if (setting < CAMERA_MODE_SETTING_COUNT) {
        append(out, KEY_CAPACITY, &length, mode_keys[mode]);
        append(out, KEY_CAPACITY, &length, "_");
    }
    append(out, KEY_CAPACITY, &length, specs[setting].key);
}

void old3ds_camera_read_preference(const char *name, const char *text) {
    int value;
    if (!console_is_old3ds() || !name || !text || !parse_value(text, &value)) {
        return;
    }
    ensure_defaults();
    if (streq(name, mode_preference_key)) {
        if (value >= 0 && value < CAMERA_MODE_COUNT) {
            std::atomic_store_explicit(&config.mode, value, std::memory_order_relaxed);
        }
        return;
    }
    char key[KEY_CAPACITY];
    for (unsigned setting = 0; setting < CAMERA_SETTING_COUNT; setting++) {
        unsigned modes = setting < CAMERA_MODE_SETTING_COUNT ? CAMERA_MODE_COUNT : 1;
        for (unsigned mode = 0; mode < modes; mode++) {
            mode_setting_key(key, mode, static_cast<CameraSetting>(setting));
            if (streq(name, key)) {
                if (valid_value(static_cast<CameraSetting>(setting), value)) {
                    *storage(mode, static_cast<CameraSetting>(setting)) = static_cast<unsigned short>(value);
                }
                return;
            }
        }
    }
}

static void append_preference(void *properties, const char *key, int value) {
    char text[12] = {};
    unsigned length = 0;
    append_int(text, sizeof(text), &length, value);
    u32 pair[2];
    make_str(&pair[0], key);
    make_str(&pair[1], text);
    reinterpret_cast<void (*)(void *, void *)>(SEAM_SaveFileStringPairVector_append)(properties, pair);
    drop_str(&pair[1]);
    drop_str(&pair[0]);
}

void old3ds_camera_append_preferences(void *properties) {
    if (!console_is_old3ds()) {
        return;
    }
    ensure_defaults();
    append_preference(properties, mode_preference_key, old3ds_camera_mode());
    char key[KEY_CAPACITY];
    for (unsigned setting = 0; setting < CAMERA_SETTING_COUNT; setting++) {
        unsigned modes = setting < CAMERA_MODE_SETTING_COUNT ? CAMERA_MODE_COUNT : 1;
        for (unsigned mode = 0; mode < modes; mode++) {
            mode_setting_key(key, mode, static_cast<CameraSetting>(setting));
            append_preference(properties, key, *storage(mode, static_cast<CameraSetting>(setting)));
        }
    }
}
