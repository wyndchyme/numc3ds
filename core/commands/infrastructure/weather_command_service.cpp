#include "../../seams.h"
#include "../weather_command_service.h"
#include "../../internal.h"
#include "../command_random.h"

enum {
    WEATHER_RAIN_LEVEL = 0x20,
    WEATHER_LIGHTNING_LEVEL = 0x2C,
    LEVEL_DATA_RAIN_LEVEL = 0xA8,
    LEVEL_DATA_RAIN_TIME = 0xAC,
    LEVEL_DATA_LIGHTNING_LEVEL = 0xB0,
    LEVEL_DATA_LIGHTNING_TIME = 0xB4,
};

using WeatherBroadcastFn = void (*)(void *, u32, const float *, int, int);

void *command_weather_get(void *source) {
    if (!source) {
        return nullptr;
    }
    void *dimension = reinterpret_cast<void *(*)(void *)>(SEAM_BlockSource_getDimension)(source);
    return dimension ? *reinterpret_cast<void **>(static_cast<u8 *>(dimension) + SEAM_Dimension_weatherOffset)
                     : nullptr;
}

static void command_weather_set_live_state(void *weather, float rain, float lightning) {
    if (!weather) {
        return;
    }
    *reinterpret_cast<float *>(static_cast<u8 *>(weather) + WEATHER_RAIN_LEVEL) = rain;
    *reinterpret_cast<float *>(static_cast<u8 *>(weather) + WEATHER_LIGHTNING_LEVEL) = lightning;
}

void command_weather_apply(void *level, void *source, int raining, int thunder, int duration_ticks) {
    u8 *live = static_cast<u8 *>(level);
    float rain = raining ? 1.0f : 0.0f;
    float lightning = thunder ? 1.0f : 0.0f;
    if (!level) {
        return;
    }
    u8 *level_data = live + SEAM_Level_levelDataOffset;
    *reinterpret_cast<float *>(live + SEAM_Level_liveRainLevel) = rain;
    *reinterpret_cast<int *>(live + SEAM_Level_liveRainTime) = duration_ticks;
    *reinterpret_cast<float *>(live + SEAM_Level_liveLightningLevel) = lightning;
    *reinterpret_cast<int *>(live + SEAM_Level_liveLightningTime) = duration_ticks;
    *reinterpret_cast<float *>(level_data + LEVEL_DATA_RAIN_LEVEL) = rain;
    *reinterpret_cast<int *>(level_data + LEVEL_DATA_RAIN_TIME) = duration_ticks;
    *reinterpret_cast<float *>(level_data + LEVEL_DATA_LIGHTNING_LEVEL) = lightning;
    *reinterpret_cast<int *>(level_data + LEVEL_DATA_LIGHTNING_TIME) = duration_ticks;
    command_weather_set_live_state(command_weather_get(source), rain, lightning);
}

void command_weather_broadcast(void *level, int raining, int thunder) {
    static const float zero_pos[3] = {0.0f, 0.0f, 0.0f};
    using broadcast_fn = void (*)(void *, int, const float *, int, void *);
    broadcast_fn broadcast = reinterpret_cast<broadcast_fn>(SEAM_Level_broadcastLevelEvent);
    if (!level) {
        return;
    }
    if (raining) {
        broadcast(level, 3001, zero_pos, 65535, nullptr);
    } else {
        broadcast(level, 3003, zero_pos, 0, nullptr);
    }
    if (thunder) {
        broadcast(level, 3002, zero_pos, 65535, nullptr);
    } else {
        broadcast(level, 3004, zero_pos, 0, nullptr);
    }
}

int command_weather_toggle_downfall(void *level, void *source) {
    int rain_time;
    if (!level) {
        return 0;
    }
    u8 *live = static_cast<u8 *>(level);
    u8 *level_data = live + SEAM_Level_levelDataOffset;
    void *weather = command_weather_get(source);
    float rain = *reinterpret_cast<float *>(live + SEAM_Level_liveRainLevel);
    int was_raining = rain > 0.0f;
    if (!was_raining) {
        rain_time = 12000 + static_cast<int>(command_random_next_u32(level) % 12000u);
        *reinterpret_cast<float *>(live + SEAM_Level_liveRainLevel) = 1.0f;
        *reinterpret_cast<int *>(live + SEAM_Level_liveRainTime) = rain_time;
        *reinterpret_cast<float *>(level_data + LEVEL_DATA_RAIN_LEVEL) = 1.0f;
        *reinterpret_cast<int *>(level_data + LEVEL_DATA_RAIN_TIME) = rain_time;
        if (weather) {
            *reinterpret_cast<float *>(static_cast<u8 *>(weather) + WEATHER_RAIN_LEVEL) = 1.0f;
        }
        static const float zero_pos[3] = {0.0f, 0.0f, 0.0f};
        reinterpret_cast<void (*)(void *, int, const float *, int, void *)>(SEAM_Level_broadcastLevelEvent)(
            level, 3001, zero_pos, 65535, nullptr);
        return 100;
    }
    rain_time = 12000 + static_cast<int>(command_random_next_u32(level) % 168000u);
    *reinterpret_cast<float *>(live + SEAM_Level_liveRainLevel) = 0.0f;
    *reinterpret_cast<int *>(live + SEAM_Level_liveRainTime) = rain_time;
    *reinterpret_cast<float *>(live + SEAM_Level_liveLightningLevel) = 0.0f;
    *reinterpret_cast<int *>(live + SEAM_Level_liveLightningTime) =
        6000 + static_cast<int>(command_random_next_u32(level) % 600u) * 20;
    *reinterpret_cast<float *>(level_data + LEVEL_DATA_RAIN_LEVEL) = 0.0f;
    *reinterpret_cast<int *>(level_data + LEVEL_DATA_RAIN_TIME) = rain_time;
    *reinterpret_cast<float *>(level_data + LEVEL_DATA_LIGHTNING_LEVEL) = 0.0f;
    *reinterpret_cast<int *>(level_data + LEVEL_DATA_LIGHTNING_TIME) =
        *reinterpret_cast<int *>(live + SEAM_Level_liveLightningTime);
    if (weather) {
        *reinterpret_cast<float *>(static_cast<u8 *>(weather) + WEATHER_RAIN_LEVEL) = 0.0f;
        *reinterpret_cast<float *>(static_cast<u8 *>(weather) + WEATHER_LIGHTNING_LEVEL) = 0.0f;
    }
    command_weather_broadcast(level, 0, 0);
    return 0;
}
