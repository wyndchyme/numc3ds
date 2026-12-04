#include "inventory_sync_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"

/* normalTick runs the inventory sync every tick. native asks getItems for a fresh copy of every slot from 9 up
   (pushed one by one so it reallocs as it grows), compares w/ cache, throws it away. all those allocs cost ~15ms
   per tick on old 3DS servers with a fragmented heap. here we read slots in place and only copy changed ones
   other classes / size changes still go native */

enum {
    SYNC_OWNER = 0x08,
    SYNC_CACHED_BEGIN = 0x0C,
    SYNC_CACHED_END = 0x10,
    SYNC_CONTAINER = 0x1C,
    SYNC_FIRST_SLOT = 9,
    SYNC_VTBL_FORCE_SLOT = 16,     /* (sync, index) -> nonzero reports the slot even when unchanged */
    SYNC_VTBL_SLOT_ID = 20,        /* (sync, index) -> slot id passed to the owner */
    CONTAINER_VTBL_GET_ITEM = 16,  /* (container, slot) -> const ItemInstance * */
    CONTAINER_VTBL_SIZE = 40,      /* (container) -> slot count */
    OWNER_VTBL_SLOT_CHANGED = 0x574,
    ITEM_INSTANCE_BYTES = 48,
};

using SyncIndexFn = int (*)(void *sync, int index);
using ContainerSizeFn = int (*)(void *container);
using ContainerItemFn = const void *(*)(void *container, int slot);
using SlotChangedFn = void (*)(void *owner, void *sync_id, int index, void *previous, const void *current, int slot);
using ItemMatchesFn = int (*)(const void *a, const void *b);
using ItemCopyFn = void *(*)(void *destination, const void *source);
using ItemDtorFn = void *(*)(void *instance);
using BroadcastFn = void (*)(void *sync);

constinit static NuMC3DS_Hook broadcast_hook{};

template <typename T> static T field(void *object, unsigned offset) {
    return *reinterpret_cast<T *>(static_cast<unsigned char *>(object) + offset);
}

static void *virtual_method(void *object, unsigned offset) {
    return (*static_cast<void ***>(object))[offset / 4];
}

static void broadcast_changes(void *sync) {
    void *native = reinterpret_cast<void *>(broadcast_hook.trampoline);
    if (field<unsigned>(sync, 0) != SEAM_PlayerInventorySync_vtable) {
        reinterpret_cast<BroadcastFn>(native)(sync);
        return;
    }
    void *container = field<void *>(sync, SYNC_CONTAINER);
    if (!container) {
        reinterpret_cast<BroadcastFn>(native)(sync);
        return;
    }
    int size = reinterpret_cast<ContainerSizeFn>(virtual_method(container, CONTAINER_VTBL_SIZE))(container);
    int count = size > SYNC_FIRST_SLOT ? size - SYNC_FIRST_SLOT : 0;
    unsigned char *cached = field<unsigned char *>(sync, SYNC_CACHED_BEGIN);
    unsigned char *cached_end = field<unsigned char *>(sync, SYNC_CACHED_END);
    if (static_cast<int>((cached_end - cached) / ITEM_INSTANCE_BYTES) != count) {
        /* first sync or a resized container: the native path replaces the whole cache */
        reinterpret_cast<BroadcastFn>(native)(sync);
        return;
    }
    auto get_item = reinterpret_cast<ContainerItemFn>(virtual_method(container, CONTAINER_VTBL_GET_ITEM));
    auto force_slot = reinterpret_cast<SyncIndexFn>(virtual_method(sync, SYNC_VTBL_FORCE_SLOT));
    for (int index = 0; index < count; index++) {
        void *previous = cached + index * ITEM_INSTANCE_BYTES;
        const void *current = get_item(container, SYNC_FIRST_SLOT + index);
        if (reinterpret_cast<ItemMatchesFn>(SEAM_ItemInstance_matches)(previous, current) && !force_slot(sync, index)) {
            continue;
        }
        /* like the native vector entry, the owner sees a snapshot that its callback cannot change */
        alignas(8) unsigned char snapshot[ITEM_INSTANCE_BYTES];
        reinterpret_cast<ItemCopyFn>(SEAM_ItemInstance_copyCtor)(snapshot, current);
        void *owner = field<void *>(sync, SYNC_OWNER);
        int slot = reinterpret_cast<SyncIndexFn>(virtual_method(sync, SYNC_VTBL_SLOT_ID))(sync, index);
        reinterpret_cast<SlotChangedFn>(virtual_method(owner, OWNER_VTBL_SLOT_CHANGED))(
            owner, static_cast<unsigned char *>(sync) + 4, index, previous, snapshot, slot);
        reinterpret_cast<ItemCopyFn>(SEAM_ItemInstance_copyAssign)(previous, snapshot);
        reinterpret_cast<ItemDtorFn>(SEAM_ItemInstance_dtor)(snapshot);
    }
}

int inventory_sync_fast_install_hooks() {
    return hook_install_pair(&broadcast_hook, SEAM_ContainerSync_broadcastChanges, broadcast_changes, 0xE92D4FF0u,
                             0xE1A05000u);
}
