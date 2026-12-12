#include <cstddef>
#include "inventory_reopen.h"
#include "inventory_native.h"
#include "inventory_session.h"
#include "hook_manager.h"
#include "state.h"
#include "../../../diagnostics/inventory_reopen_trace.h"

/* ContainerOpenPacket fields read by CLegacyClientNetworkHandler::handleContainerOpenPacket (0048ED2C) */
struct ContainerOpenPacketView {
    u8 header[6];
    s8 window_id;
    s8 type;
};
static_assert(offsetof(ContainerOpenPacketView, window_id) == 6 && offsetof(ContainerOpenPacketView, type) == 7);

/* ContainerManagerModel: vtable +8/+C get/set the window id (+8), +10/+14 get/set the type (+9) */
struct ContainerManagerView {
    u32 vtable;
    u32 unknown;
    s8 window_id;
    s8 type;
};
static_assert(offsetof(ContainerManagerView, window_id) == 8 && offsetof(ContainerManagerView, type) == 9);

/* Player +125C: weak_ptr<ContainerManagerModel>, read the same way by handleContainerClosePacket (0048FBC0) */
struct ContainerManagerReference {
    const ContainerManagerView *object;
    void *control;
};

enum : s8 { WINDOW_TYPE_INVENTORY = -1 };

constinit static NuMC3DS_Hook open_hook{};

bool inventory_is_player_inventory_screen(u32 vtable) {
    return vtable == SEAM_ContainerInventoryScreen_vtable || vtable == SEAM_CraftingScreen_vtable ||
           vtable == SEAM_ContainerCreativeScreen_vtable;
}

/* whether the player's live container manager already has this packet's window id and type */
static bool is_open_container(const void *player, const ContainerOpenPacketView *packet) {
    const auto *manager = reinterpret_cast<const ContainerManagerReference *>(static_cast<const u8 *>(player) +
                                                                              SEAM_Player_containerManagerOffset);
    return manager->object && manager->control &&
           (reinterpret_cast<int (*)(const void *)>(SEAM_SharedOwner_isAlive))(manager->control) &&
           manager->object->window_id == packet->window_id && manager->object->type == packet->type;
}

/* the screen to keep when this packet reopens the container that is already open, nullptr otherwise */
static void *reopened_screen(const void *handler, const ContainerOpenPacketView *packet) {
    /* the native handler reads its player from handler +24 -> +30 */
    const void *owner = *reinterpret_cast<void *const *>(static_cast<const u8 *>(handler) + 0x24);
    const void *player = owner ? *reinterpret_cast<void *const *>(static_cast<const u8 *>(owner) + 0x30) : nullptr;
    void *game = s->host.minecraft_game;
    if (!player || !game) {
        return nullptr;
    }
    bool inventory = packet->type == WINDOW_TYPE_INVENTORY;
    /* the inventory is always window 0, but when the player opened it locally the manager still has the local id and
       type until the game's own open path runs once, so only other containers are matched against the manager */
    if (!inventory && !is_open_container(player, packet)) {
        return nullptr;
    }
    void *client = (reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance))(game);
    void *screen = client ? (reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getScreen))(client) : nullptr;
    if (!screen) {
        return nullptr;
    }
    /* the top screen must belong to this container: an inventory screen for the inventory, any other container
       screen for the rest. With a dialog or another screen on top the game's own path runs */
    InventoryNative candidate{};
    if (!inventory_native_open(&candidate, screen) ||
        inventory != inventory_is_player_inventory_screen(*static_cast<const u32 *>(screen))) {
        return nullptr;
    }
    return screen;
}

static void on_container_open(void *handler, const void *source, const ContainerOpenPacketView *packet) {
    if (void *screen = reopened_screen(handler, packet)) {
        int discarded = inventory_session_discard_carried(screen);
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_inventory_reopen(packet->window_id, packet->type, discarded));
        return;
    }
    (reinterpret_cast<void (*)(void *, const void *, const ContainerOpenPacketView *)>(open_hook.trampoline))(
        handler, source, packet);
}

int inventory_reopen_install() {
    return hook_install_pair(&open_hook, SEAM_ClientNetworkHandler_handleContainerOpenPacket, on_container_open,
                             0xE92D41F0u, 0xE1A06000u);
}
