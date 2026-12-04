#include "game_views.h"
#include "block_hit_feedback.h"
#include "../hook_manager.h"
#include "../rt.h"
#include "../world/block_source_blocks.h"

enum {
    LISTENERS_BEGIN = 0x74,
    LISTENERS_END = 0x78,
    LEVEL_EVENT_SLOT = 0x54 / 4,
    BLOCK_HIT_EVENT = 2014,
    BLOCK_FACES = 6
};

constinit static NuMC3DS_Hook crack_hook{};

/* the authoritative local player has no remote ServerPlayer login to receive its own action packet, Deliver its hit
   event locally and exclude that player from the dimension broadcast, Guest players keep the native server request */
static void crack_block(void *player, const int *position, int face) {
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getLevel)(player);
    if (reinterpret_cast<int (*)(void *)>(SEAM_Level_isClientSide)(level)) {
        reinterpret_cast<void (*)(void *, const int *, int)>(crack_hook.trampoline)(player, position, face);
        return;
    }
    if (static_cast<unsigned>(face) >= BLOCK_FACES) {
        return;
    }
    void *region = static_cast<EntityView *>(player)->region;
    u8 block[2];
    block_source_get_block_data(block, region, position);
    if (!block[0]) {
        return;
    }
    int data = block[0] | static_cast<unsigned>(block[1]) << 8 | static_cast<unsigned>(face) << 16;
    const float center[3] = {position[0] + 0.5f, position[1] + 0.5f, position[2] + 0.5f};
    unsigned index = 0;
    while (index < static_cast<unsigned>(*reinterpret_cast<void ***>(static_cast<u8 *>(level) + LISTENERS_END) -
                                         *reinterpret_cast<void ***>(static_cast<u8 *>(level) + LISTENERS_BEGIN))) {
        void *listener = (*reinterpret_cast<void ***>(static_cast<u8 *>(level) + LISTENERS_BEGIN))[index++];
        void **methods = *static_cast<void ***>(listener);
        reinterpret_cast<void (*)(void *, int, const float *, int)>(methods[LEVEL_EVENT_SLOT])(
            listener, BLOCK_HIT_EVENT, center, data);
    }
    reinterpret_cast<void (*)(void *, void *, int, const float *, int, void *)>(SEAM_Level_sendLevelEventPacket)(
        level, region, BLOCK_HIT_EVENT, center, data, player);
}

int block_hit_feedback_install() {
    return hook_install_layer_pair(&crack_hook, SEAM_Player_sendContinueDestroyAction, crack_block, 0xE92D40F0u,
                                   0xE1A04001u);
}
