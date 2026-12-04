#ifndef NUMC3DS_END_TERRAIN_H
#define NUMC3DS_END_TERRAIN_H
#include <3ds/types.h>
#include <cstddef>

struct SimplexNoise;

struct EndTerrainVolume {
    u8 *begin;
    u8 *end;
    u8 *capacity_end;
    u32 reserved;
    u32 width;
    u32 height;
    u32 depth;
};

static_assert(offsetof(EndTerrainVolume, height) == 0x14);
static_assert(sizeof(EndTerrainVolume) == 0x1C);

struct EndGeneratorNoiseView {
    u8 reserved00[0x18];
    const void *lower;
    const void *upper;
    const void *selector;
    const SimplexNoise *islands;
};

static_assert(offsetof(EndGeneratorNoiseView, lower) == 0x18);
static_assert(offsetof(EndGeneratorNoiseView, upper) == 0x1C);
static_assert(offsetof(EndGeneratorNoiseView, selector) == 0x20);
static_assert(offsetof(EndGeneratorNoiseView, islands) == 0x24);

inline constexpr int END_DENSITY_HEIGHT = 33;
inline constexpr int END_DENSITY_SAMPLES = 3 * END_DENSITY_HEIGHT * 3;

float end_island_height(const void *source, int chunk_x, int chunk_z, int sample_x, int sample_z);
void end_get_heights(void *source, float *output, int x, int y, int z);
void end_prepare_heights(void *source, void *volume, int chunk_x, int chunk_z);
int end_terrain_install();

#endif
