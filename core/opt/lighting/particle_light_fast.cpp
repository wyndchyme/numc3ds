#include "world/world_views.h"
#include "opt/particle/particle_view.h"
#include "game_views.h"
#include "particle_light_fast.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../util/math_util.h"
#include "../../world/chunk/level_chunk_storage.h"

enum {
    CHUNK_DEFAULT_SKYLIGHT = 0xB44,
    CHUNK_DEFAULT_BLOCK_LIGHT = 0xB45,
};

using GetColorFn = Color (*)(const u8 *light);

constinit static NuMC3DS_Hook particle_light_hook{};

static inline void sample_light(const u8 *region, const u8 *chunk, int x, int y, int z, u8 *out_sky, u8 *out_block) {
    short height_limit = reinterpret_cast<const BlockSourceView *>(region)->height;
    if (y < 0 || y >= height_limit) {
        *out_sky = region[60];
        *out_block = region[61];
        return;
    }

    int cx = x >> 4;
    int cz = z >> 4;
    const u8 *target_chunk = chunk;
    if (!target_chunk || reinterpret_cast<const LevelChunkView *>(target_chunk)->position[0] != cx ||
        reinterpret_cast<const LevelChunkView *>(target_chunk)->position[1] != cz) {
        const u8 *cached = static_cast<const u8 *>(reinterpret_cast<const BlockSourceView *>(region)->cached_chunk);
        if (cached && reinterpret_cast<const LevelChunkView *>(cached)->position[0] == cx &&
            reinterpret_cast<const LevelChunkView *>(cached)->position[1] == cz) {
            target_chunk = cached;
        } else {
            int chunk_pos[2];
            chunk_pos[0] = cx;
            chunk_pos[1] = cz;
            target_chunk =
                reinterpret_cast<const u8 *(*)(const u8 *, const int *)>(SEAM_GetLevelChunk)(region, chunk_pos);
        }
    }

    if (!target_chunk) {
        *out_sky = region[60];
        *out_block = region[61];
        return;
    }

    u32 section = static_cast<u32>(y) >> 4;
    u32 section_count = level_chunk_subchunk_count(target_chunk);
    if (section >= section_count) {
        *out_sky = target_chunk[CHUNK_DEFAULT_SKYLIGHT];
        *out_block = target_chunk[CHUNK_DEFAULT_BLOCK_LIGHT];
        return;
    }

    const u8 *subchunk = reinterpret_cast<const u8 *>(level_chunk_subchunk(target_chunk, section));
    if (!subchunk) {
        *out_sky = 0;
        *out_block = 0;
        return;
    }

    const u8 *light_array = reinterpret_cast<const SubChunkView *>(subchunk)->light;
    if (!light_array) {
        *out_sky = 0;
        *out_block = 0;
        return;
    }

    u32 idx = ((static_cast<u32>(x) & 15u) << 8) | ((static_cast<u32>(z) & 15u) << 4) | (static_cast<u32>(y) & 15u);
    u8 val = light_array[idx];
    *out_sky = val >> 4;
    *out_block = val & 15u;
}

Color particle_get_light_color_fast(const void *particle, float partial_ticks) {
    const float *pos = static_cast<const ParticleView *>(particle)->position;
    const float *old_pos = static_cast<const ParticleView *>(particle)->previous_position;
    float px = old_pos[0] + (pos[0] - old_pos[0]) * partial_ticks;
    float py = old_pos[1] + (pos[1] - old_pos[1]) * partial_ticks;
    float pz = old_pos[2] + (pos[2] - old_pos[2]) * partial_ticks;

    int bx = fast_floor(px);
    int by = fast_floor(py);
    int bz = fast_floor(pz);

    const u8 *region = static_cast<const u8 *>(static_cast<const ParticleView *>(particle)->region);
    u8 min_light = *reinterpret_cast<const u8 *>(SEAM_Light_minLight);
    short height_limit = reinterpret_cast<const BlockSourceView *>(region)->height;

    u32 lx = static_cast<u32>(bx) & 15u;
    u32 lz = static_cast<u32>(bz) & 15u;
    u32 ly = static_cast<u32>(by) & 15u;

    u8 max_sky;
    u8 max_block;

    const u8 *chunk = static_cast<const u8 *>(reinterpret_cast<const BlockSourceView *>(region)->cached_chunk);
    if (lx != 0 && lx != 15 && lz != 0 && lz != 15 && ly != 0 && ly != 15 && by > 0 && (by + 1) < height_limit &&
        chunk && reinterpret_cast<const LevelChunkView *>(chunk)->position[0] == (bx >> 4) &&
        reinterpret_cast<const LevelChunkView *>(chunk)->position[1] == (bz >> 4)) {
        u32 section = static_cast<u32>(by) >> 4;
        u32 section_count = level_chunk_subchunk_count(chunk);
        if (section >= section_count) {
            max_sky = chunk[CHUNK_DEFAULT_SKYLIGHT];
            max_block = chunk[CHUNK_DEFAULT_BLOCK_LIGHT];
        } else {
            const u8 *subchunk = reinterpret_cast<const u8 *>(level_chunk_subchunk(chunk, section));
            if (subchunk) {
                const u8 *light_array = reinterpret_cast<const SubChunkView *>(subchunk)->light;
                if (light_array) {
                    u32 base = (lx << 8) | (lz << 4) | ly;
                    u8 v0 = light_array[base];
                    u8 v1 = light_array[base + 1];
                    u8 v2 = light_array[base - 1];
                    u8 v3 = light_array[base - 16];
                    u8 v4 = light_array[base + 16];
                    u8 v5 = light_array[base + 256];
                    u8 v6 = light_array[base - 256];

                    max_sky = v0 >> 4;
                    max_block = v0 & 15u;

#define CHECK_NIBBLES(v)   \
    do {                   \
        u8 s = (v) >> 4;   \
        u8 b = (v) & 15u;  \
        if (s > max_sky)   \
            max_sky = s;   \
        if (b > max_block) \
            max_block = b; \
    } while (0)

                    CHECK_NIBBLES(v1);
                    CHECK_NIBBLES(v2);
                    CHECK_NIBBLES(v3);
                    CHECK_NIBBLES(v4);
                    CHECK_NIBBLES(v5);
                    CHECK_NIBBLES(v6);
#undef CHECK_NIBBLES
                } else {
                    max_sky = 0;
                    max_block = 0;
                }
            } else {
                max_sky = 0;
                max_block = 0;
            }
        }
    } else {
        sample_light(region, chunk, bx, by, bz, &max_sky, &max_block);

        u8 s;
        u8 b;
        sample_light(region, chunk, bx, by + 1, bz, &s, &b);
        if (s > max_sky) {
            max_sky = s;
        }
        if (b > max_block) {
            max_block = b;
        }

        sample_light(region, chunk, bx, by - 1, bz, &s, &b);
        if (s > max_sky) {
            max_sky = s;
        }
        if (b > max_block) {
            max_block = b;
        }

        sample_light(region, chunk, bx, by, bz - 1, &s, &b);
        if (s > max_sky) {
            max_sky = s;
        }
        if (b > max_block) {
            max_block = b;
        }

        sample_light(region, chunk, bx, by, bz + 1, &s, &b);
        if (s > max_sky) {
            max_sky = s;
        }
        if (b > max_block) {
            max_block = b;
        }

        sample_light(region, chunk, bx + 1, by, bz, &s, &b);
        if (s > max_sky) {
            max_sky = s;
        }
        if (b > max_block) {
            max_block = b;
        }

        sample_light(region, chunk, bx - 1, by, bz, &s, &b);
        if (s > max_sky) {
            max_sky = s;
        }
        if (b > max_block) {
            max_block = b;
        }
    }

    if (max_block < min_light) {
        max_block = min_light;
    }

    u8 light_bytes[2];
    light_bytes[0] = max_sky;
    light_bytes[1] = max_block;

    return (reinterpret_cast<GetColorFn>(SEAM_LightTexture_getColorForUV))(light_bytes);
}

int particle_light_fast_install_hooks() {
    particle_light_hook.target = SEAM_Particle_getLightColor;
    particle_light_hook.replacement = reinterpret_cast<u32>(particle_get_light_color_fast);
    particle_light_hook.expected[0] = 0xE92D40F0u;
    particle_light_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&particle_light_hook)) {
        return -71;
    }
    return 0;
}
