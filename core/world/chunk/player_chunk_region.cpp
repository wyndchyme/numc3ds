#include "player_chunk_region.h"
#include "chunk_stencil.h"
#include "../../hook_manager.h"
#include "../../seams.h"

enum { PLAYER_PRIMARY_SOURCE = 0x11E4, SOURCE_PLAYER = 0x98, CHUNK_BLOCKS = 16 };

constinit static NuMC3DS_Hook constructor_hook{}, radius_hook{};

static int primary_radius(int radius) {
    /* the stencil's outer columns need one more ring for lighting and
       decoration before every loading unit can finish */
    int minimum = (chunk_stencil_reach() + 1) * CHUNK_BLOCKS;
    return radius > 1 && radius < minimum ? minimum : radius;
}

static void *construct(void *source, void *player, void *parent, int radius) {
    /* prepareRegion constructs the primary view first, then a separate small auxiliary view. tickWorld only reads
       chunks from the primary view */
    if (player && !*reinterpret_cast<void **>(static_cast<unsigned char *>(player) + PLAYER_PRIMARY_SOURCE)) {
        radius = primary_radius(radius);
    }
    return (reinterpret_cast<void *(*)(void *, void *, void *, int)>(constructor_hook.trampoline))(source, player,
                                                                                                   parent, radius);
}

static void set_radius(void *source, int radius) {
    void *player = *reinterpret_cast<void **>(static_cast<unsigned char *>(source) + SOURCE_PLAYER);
    if (player && *reinterpret_cast<void **>(static_cast<unsigned char *>(player) + PLAYER_PRIMARY_SOURCE) == source) {
        radius = primary_radius(radius);
    }
    reinterpret_cast<void (*)(void *, int)>(radius_hook.trampoline)(source, radius);
}

int player_chunk_region_install() {
    int result =
        hook_install_pair(&constructor_hook, SEAM_PlayerChunkSource_constructor, construct, 0xE92D4070u, 0xE1A05003u);
    if (result) {
        return result;
    }
    return hook_install_pair(&radius_hook, SEAM_PlayerChunkSource_setRadius, set_radius, 0xE92D4030u, 0xE3510001u);
}
