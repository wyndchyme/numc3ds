#include "world/world_views.h"
#include "weather_service.h"
#include "../rt.h"

enum {
    WEATHER_PREVIOUS_RAIN = 0x18,
    WEATHER_RAIN = 0x20,
    WEATHER_PREVIOUS_LIGHTNING = 0x24,
    WEATHER_LIGHTNING = 0x2C,
    LEVEL_RAIN = 0x130,
    LEVEL_RAIN_TIME = 0x134,
    LEVEL_LIGHTNING = 0x138,
    LEVEL_LIGHTNING_TIME = 0x13C,
};

void *weather_of(void *level) {
    void *dim = reinterpret_cast<GetDimensionFn>(SEAM_Level_getDimension)(level, 0);
    return dim ? static_cast<DimensionView *>(dim)->weather : nullptr;
}

static void weather_sync_mirror(void *w, float rain, float lit) {
    if (!w) {
        return;
    }
    *reinterpret_cast<float *>(static_cast<unsigned char *>(w) + WEATHER_PREVIOUS_RAIN) = rain;
    *reinterpret_cast<float *>(static_cast<unsigned char *>(w) + WEATHER_RAIN) = rain;
    *reinterpret_cast<float *>(static_cast<unsigned char *>(w) + WEATHER_PREVIOUS_LIGHTNING) = lit;
    *reinterpret_cast<float *>(static_cast<unsigned char *>(w) + WEATHER_LIGHTNING) = lit;
}

void weather_apply(void *level, int raining, int thunder, int durationTicks) {
    unsigned char *L = static_cast<unsigned char *>(level);
    float rain = raining ? 1.0f : 0.0f;
    float lit = thunder ? 1.0f : 0.0f;
    if (durationTicks < 20) {
        durationTicks = 20;
    }
    *reinterpret_cast<float *>(L + LEVEL_RAIN) = rain;
    *reinterpret_cast<int *>(L + LEVEL_RAIN_TIME) = durationTicks;
    *reinterpret_cast<float *>(L + LEVEL_LIGHTNING) = lit;
    *reinterpret_cast<int *>(L + LEVEL_LIGHTNING_TIME) = durationTicks;
    weather_sync_mirror(weather_of(level), rain, lit);
}

void weather_sync_remote(void *level, float rain, float lightning) {
    unsigned char *live = static_cast<unsigned char *>(level);
    if (!live) {
        return;
    }
    if (!(rain >= 0.0f && rain <= 1.0f) || !(lightning >= 0.0f && lightning <= 1.0f)) {
        return;
    }
    *reinterpret_cast<float *>(live + LEVEL_RAIN) = rain;
    *reinterpret_cast<float *>(live + LEVEL_LIGHTNING) = lightning;
    weather_sync_mirror(weather_of(level), rain, lightning);
}
