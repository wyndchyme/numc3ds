#include "game_views.h"
#include "../../diagnostics/messages.h"
#include "render_distance.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../util/console_model.h"

enum {
    OLD3DS_DISTANCE_MAXIMUM = 3,
    OPTIONS_DISTANCE_VALUES = 0x1D4,
};

struct DistanceValues {
    int *begin, *end, *capacity;
};
constinit static NuMC3DS_Hook initialize_hook{};
constinit static int minimum{}, default_chunks{}, warning_acknowledged{};

int render_distance_minimum() {
    return minimum;
}
int render_distance_default() {
    return default_chunks;
}
int render_distance_maximum() {
    return console_is_old3ds() ? OLD3DS_DISTANCE_MAXIMUM : default_chunks + 3;
}
int render_distance_warning_acknowledged() {
    return warning_acknowledged;
}

int render_distance_get(void *options) {
    return options ? reinterpret_cast<int (*)(void *, const void *)>(SEAM_Options_getInt)(
                         options, reinterpret_cast<const void *>(SEAM_Options_renderDistance))
                   : default_chunks;
}

void render_distance_set(void *options, int chunks) {
    if (!options) {
        return;
    }
    if (chunks < minimum) {
        chunks = minimum;
    }
    if (chunks > render_distance_maximum()) {
        chunks = render_distance_maximum();
    }
    if (chunks != render_distance_get(options)) {
        reinterpret_cast<void (*)(void *, const void *, int)>(SEAM_Options_setInt)(
            options, reinterpret_cast<const void *>(SEAM_Options_renderDistance), chunks);
    }
}

void render_distance_acknowledge_warning(void *options) {
    warning_acknowledged = 1;
    if (options) {
        static_cast<OptionsView *>(options)->dirty = 1;
    }
}

void render_distance_read_preference(const char *name, const char *value) {
    if (streq(name, "gfx_renderdistance_warning_shown") && streq(value, "1")) {
        warning_acknowledged = 1;
    }
}

void render_distance_append_preferences(void *properties) {
    u32 pair[2];
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&pair[0], "gfx_renderdistance_warning_shown", &scratch);
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&pair[1], warning_acknowledged ? "1" : "0", &scratch);
    reinterpret_cast<void (*)(void *, void *)>(SEAM_SaveFileStringPairVector_append)(properties, pair);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&pair[1]);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&pair[0]);
}

static int expand_values(DistanceValues *values) {
    unsigned count = static_cast<unsigned>(render_distance_maximum() - minimum + 1);
    if (!values || count < 2 || count > 256) {
        return 0;
    }
    int *owned = static_cast<int *>(
        reinterpret_cast<void *(*)(unsigned, int)>(SEAM_gstd_allocator_allocate)(count * sizeof(int), 0));
    if (!owned) {
        return 0;
    }
    for (unsigned i = 0; i < count; i++) {
        owned[i] = minimum + static_cast<int>(i);
    }
    if (values->begin) {
        reinterpret_cast<void (*)(void *, unsigned, int)>(SEAM_gstd_allocator_deallocate)(
            values->begin, values->capacity - values->begin, 0);
    }
    values->begin = owned;
    values->end = values->capacity = owned + count;
    return 1;
}

static void initialize_options(void *options, void *platform) {
    reinterpret_cast<void (*)(void *, void *)>(initialize_hook.trampoline)(options, platform);
    if (!expand_values(reinterpret_cast<DistanceValues *>(static_cast<u8 *>(options) + OPTIONS_DISTANCE_VALUES))) {
        diagnostic_message(DIAGNOSTIC_RENDER_DISTANCE_CHOICES_ALLOCATION_FAILED);
    }
    if (console_is_old3ds()) {
        render_distance_set(options, render_distance_get(options));
    }
}

int render_distance_install() {
    DistanceValues *limits = reinterpret_cast<DistanceValues *>(SEAM_Options_renderDistanceLimits);
    if (!limits->begin || limits->end - limits->begin < 2) {
        return -1;
    }
    default_chunks = limits->begin[1];
    if (console_is_old3ds() && default_chunks > OLD3DS_DISTANCE_MAXIMUM) {
        default_chunks = OLD3DS_DISTANCE_MAXIMUM;
    }
    minimum = 1;
    if (minimum < 1 || default_chunks < minimum || default_chunks > 32) {
        return -1;
    }
    if (!expand_values(limits)) {
        return -1;
    }
    void *options = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    if (options &&
        !expand_values(reinterpret_cast<DistanceValues *>(static_cast<u8 *>(options) + OPTIONS_DISTANCE_VALUES))) {
        return -1;
    }
    if (options && console_is_old3ds()) {
        render_distance_set(options, render_distance_get(options));
    }
    return hook_install_pair(&initialize_hook, SEAM_Options_initialize, initialize_options, 0xE92D43F3u, 0xE1A04000u);
}
