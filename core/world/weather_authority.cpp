#include "world/world_views.h"
#include "weather_authority.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../state.h"

enum {
    WEATHER_DIMENSION = 0x38,
};

using WeatherTickFn = void (*)(void *);
using LevelIsClientSideFn = int (*)(void *);

constinit static NuMC3DS_Hook weather_tick_hook{};

static void on_weather_tick(void *weather) {
    void *level;

    if (weather) {
        void *dimension = *reinterpret_cast<void **>(static_cast<u8 *>(weather) + WEATHER_DIMENSION);
        level = dimension ? static_cast<DimensionView *>(dimension)->level : nullptr;
        if (level && reinterpret_cast<LevelIsClientSideFn>(SEAM_Level_isClientSide)(level)) {
            return;
        }
    }

    reinterpret_cast<WeatherTickFn>(weather_tick_hook.trampoline)(weather);
}

int weather_authority_install() {
    zero(&weather_tick_hook, sizeof(weather_tick_hook));
    weather_tick_hook.target = SEAM_Weather_tick;
    weather_tick_hook.replacement = reinterpret_cast<u32>(on_weather_tick);
    weather_tick_hook.expected[0] = 0xE92D43F0u;
    weather_tick_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&weather_tick_hook)) {
        return -95;
    }
    return 0;
}
