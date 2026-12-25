#include <3ds.h>
#include "structure_search_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

/* entering a world looks for the nearest ocean monument and woodland mansion, so cartographers only sell maps to those
   inside the world. the native search goes out 100 rings of cells, several seconds of biome reads when the nearest one
   is far away, and then drops a result outside the world. here it stops after the last ring with a cell that reaches
   into the world. finding nothing and finding one outside both clear the same flag, and nothing reads the position
   without it. other searches, such as /locate, keep their full range */

struct Position {
    s32 x, y, z;
};

using FindInCells = int (*)(void *, void *, const Position *, Position *, s32, s32, s32, s32, s32, s32);

constinit static NuMC3DS_Hook setup_hook{}, find_hook{};
/* thread storage of the thread that is setting up the maps, worldgen workers can search at the same time */
constinit static volatile const void *setup_thread{};

static s32 cell_of(s32 chunk, s32 spacing) {
    return (chunk < 0 ? chunk - spacing + 1 : chunk) / spacing;
}

static s32 rings_on_axis(s32 position, s32 center, s32 size, s32 spacing) {
    const s32 cell = cell_of(position >> 4, spacing);
    const s32 below = cell - cell_of(center - size / 2, spacing);
    const s32 above = cell_of(center + size / 2 - 1, spacing) - cell;
    const s32 most = below > above ? below : above;
    return most > 0 ? most : 0;
}

static int find_in_cells(void *source, void *feature, const Position *from, Position *found, s32 spacing, s32 separation,
                         s32 salt, s32 average, s32 rings, s32 skip_existing) {
    if (setup_thread == getThreadLocalStorage() && spacing > 0) {
        const s32 *center = reinterpret_cast<const s32 *>(SEAM_World_centerChunk);
        const s32 x = rings_on_axis(from->x, center[0], *reinterpret_cast<const s32 *>(SEAM_World_chunksWide), spacing);
        const s32 z = rings_on_axis(from->z, center[1], *reinterpret_cast<const s32 *>(SEAM_World_chunksDeep), spacing);
        const s32 needed = x > z ? x : z;
        rings = needed < rings ? needed : rings;
    }
    return reinterpret_cast<FindInCells>(find_hook.trampoline)(source, feature, from, found, spacing, separation, salt,
                                                               average, rings, skip_existing);
}

static void setup_player_maps(void *level, void *player) {
    setup_thread = getThreadLocalStorage();
    reinterpret_cast<void (*)(void *, void *)>(setup_hook.trampoline)(level, player);
    setup_thread = nullptr;
}

int structure_search_fast_install() {
    if (int result = hook_install_pair(&find_hook, SEAM_StructureFeature_findInCells, find_in_cells, 0xE92D5FFFu,
                                       0xE3A05000u)) {
        return result;
    }
    return hook_install_pair(&setup_hook, SEAM_Level_setupPlayerMaps, setup_player_maps, 0xE92D4FF3u, 0xE24DD044u);
}
