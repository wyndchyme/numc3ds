#include "world/world_views.h"
#include "game_views.h"
#include "light_read_fast.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../extension.h"
#include "../../world/chunk/level_chunk_storage.h"
#include "subchunk_light_read.h"
#include "../../../diagnostics/light_audit.h"
#include "../../../diagnostics/sd_logger.h"

enum {
    CHUNK_DEFAULT_SKYLIGHT = 0xB44,
    CHUNK_DEFAULT_BLOCK_LIGHT = 0xB45,
};

#ifndef NUMC3DS_EXTENSION_FAST_READS
#define NUMC3DS_EXTENSION_FAST_READS 0
#endif

constinit static NuMC3DS_Hook light_read_hook{};

void light_read_stock_color(u8 *result, const void *source, const int *position, const u8 *ambient) {
    reinterpret_cast<void (*)(u8 *, const void *, const int *, const u8 *)>(light_read_hook.trampoline)(
        result, source, position, ambient);
}

static void read_light_color(u8 *result, const u8 *source, const int *position, const u8 *ambient) {
    u8 sky;
    u8 block;
    u8 amb = *ambient;
    int y = position[1];

#if NUMC3DS_EXTENSION_FAST_READS
    if (numc3ds_extension_try_light(source, position, amb, &result[0], &result[1])) {
        return;
    }
#endif

    if (y < 0 || y >= reinterpret_cast<const BlockSourceView *>(source)->height) {
        sky = source[60];
        block = source[61];
        if (block < amb) {
            block = amb;
        }
        result[0] = sky;
        result[1] = block;
        return;
    }

    const u8 *chunk = static_cast<const u8 *>(reinterpret_cast<const BlockSourceView *>(source)->cached_chunk);
    if (chunk && reinterpret_cast<const LevelChunkView *>(chunk)->position[0] == (position[0] >> 4) &&
        reinterpret_cast<const LevelChunkView *>(chunk)->position[1] == (position[2] >> 4)) {
        const u8 *subchunk = reinterpret_cast<const u8 *>(level_chunk_subchunk(chunk, static_cast<u32>(y) >> 4));
        if (!subchunk) {
            sky = chunk[CHUNK_DEFAULT_SKYLIGHT];
            block = chunk[CHUNK_DEFAULT_BLOCK_LIGHT];
        } else {
            u32 idx = ((static_cast<u32>(position[0]) & 15u) << 8) | ((static_cast<u32>(position[2]) & 15u) << 4) |
                      (static_cast<u32>(y) & 15u);
            u8 val = subchunk_light_read(reinterpret_cast<const SubChunk *>(subchunk), idx);
            sky = val >> 4;
            block = val & 15u;
        }
        if (sd_logger_enabled()) {
            light_audit_check(chunk, position, sky);
        }
        if (block < amb) {
            block = amb;
        }
        result[0] = sky;
        result[1] = block;
        return;
    }

    light_read_stock_color(result, source, position, ambient);
}

int light_read_fast_install_hooks() {
    light_read_hook.target = SEAM_BlockSource_getLightColor;
    light_read_hook.replacement = reinterpret_cast<u32>(read_light_color);
    light_read_hook.expected[0] = 0xE92D40F0u;
    light_read_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&light_read_hook) ? -70 : 0;
}
