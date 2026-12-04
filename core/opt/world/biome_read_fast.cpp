#include "game_views.h"
#include "biome_read_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

enum {
    BLOCK_SOURCE_CACHED_CHUNK = 0x34,
    BLOCK_SOURCE_HEIGHT = 0x18,
};

constinit static NuMC3DS_Hook biome_hook{};

static void *read_biome(const void *source, const int position[3]) {
    const unsigned char *bytes = static_cast<const unsigned char *>(source);
    const unsigned char *chunk = *reinterpret_cast<const unsigned char *const *>(bytes + BLOCK_SOURCE_CACHED_CHUNK);
    /* the native query samples Y=0 regardless of the supplied position's Y */
    if (chunk && *reinterpret_cast<const short *>(bytes + BLOCK_SOURCE_HEIGHT) > 0 &&
        reinterpret_cast<const LevelChunkView *>(chunk)->position[0] == position[0] >> 4 &&
        reinterpret_cast<const LevelChunkView *>(chunk)->position[1] == position[2] >> 4) {
        unsigned column =
            (static_cast<unsigned>(position[0]) & 15u) | ((static_cast<unsigned>(position[2]) & 15u) << 4);
        void *biome = reinterpret_cast<void *const *>(SEAM_BiomePointerTable)[chunk[0x80 + column]];
        if (biome) {
            return biome;
        }
    }
    return (reinterpret_cast<void *(*)(const void *, const int *)>(biome_hook.trampoline))(source, position);
}

int biome_read_fast_install_hooks() {
    return hook_install_pair(&biome_hook, SEAM_BlockSource_getBiome, read_biome, 0xE92D4030u, 0xE24DD01Cu);
}
