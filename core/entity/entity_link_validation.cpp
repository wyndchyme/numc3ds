#include "entity_link_validation.h"
#include "../hook_manager.h"
#include "../seams.h"

enum { LEVEL_OFFSET = 0x2c, LINK_OFFSET = 8, PARENT_ID_OFFSET = 8, RIDER_ID_OFFSET = 16 };

using LevelFetchEntityFn = void *(*)(void *, u32, u32, u32, u32);

constinit static NuMC3DS_Hook link_hook{};

static void *fetch_entity(void *level, const u8 *link, u32 offset) {
    const u32 *id = reinterpret_cast<const u32 *>(link + offset);
    return reinterpret_cast<LevelFetchEntityFn>(SEAM_Level_fetchEntity)(level, 0, id[0], id[1], 0);
}

/* MCPE 1.1.5 discards a link whose entities are not both loaded, the 3DS handler queues it on the
   handler instead, and a spawn packet with a misread link count queues thousands per packet */
static void receive_link(void *handler, void *sender, const void *packet) {
    void *level = *reinterpret_cast<void *const *>(static_cast<const u8 *>(handler) + LEVEL_OFFSET);
    const u8 *link = static_cast<const u8 *>(packet) + LINK_OFFSET;
    if (level && fetch_entity(level, link, PARENT_ID_OFFSET) && fetch_entity(level, link, RIDER_ID_OFFSET)) {
        reinterpret_cast<void (*)(void *, void *, const void *)>(link_hook.trampoline)(handler, sender, packet);
    }
}

int entity_link_validation_install() {
    return hook_install_pair(&link_hook, SEAM_ClientNetworkHandler_handleEntityLink, receive_link, 0xE92D40F0u,
                             0xE1A05000u);
}
