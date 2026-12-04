#ifndef NUMC3DS_RESOURCE_PACK_MANAGER_VIEW_H
#define NUMC3DS_RESOURCE_PACK_MANAGER_VIEW_H

#include "../rt.h"
#include "../native_string.h"

/* native pack stack categories, in ResourcePackManager order */
enum ResourcePackStackCategory {
    RESOURCE_PACK_STACK_PRIORITY,
    RESOURCE_PACK_STACK_BEHAVIOR,
    RESOURCE_PACK_STACK_WORLD,
    RESOURCE_PACK_STACK_GLOBAL,
    RESOURCE_PACK_STACK_VANILLA,
    RESOURCE_PACK_STACK_COUNT
};

/* setPackStack/rebuildPackGroup use a different order from the stored slots */
enum ResourcePackGroup {
    RESOURCE_PACK_GROUP_PRIORITY,
    RESOURCE_PACK_GROUP_WORLD,
    RESOURCE_PACK_GROUP_BEHAVIOR,
    RESOURCE_PACK_GROUP_GLOBAL,
    RESOURCE_PACK_GROUP_VANILLA
};

/* ResourcePackManager. getResource reads merged_stack; the category stacks feed setPackStack */
struct ResourcePackManagerView {
    u8 reserved00[0x24];
    void *stacks[RESOURCE_PACK_STACK_COUNT];
    void *merged_stack;
    NativeGstdString language;
    u8 reload_requested;
    u8 reserved41[0x3];
    u32 geometry_hash;
};

static_assert(offsetof(ResourcePackManagerView, stacks) == 0x24, "ResourcePackManagerView.stacks");
static_assert(offsetof(ResourcePackManagerView, merged_stack) == 0x38, "ResourcePackManagerView.merged_stack");
static_assert(offsetof(ResourcePackManagerView, language) == 0x3C, "ResourcePackManagerView.language");
static_assert(offsetof(ResourcePackManagerView, reload_requested) == 0x40, "ResourcePackManagerView.reload_requested");
static_assert(offsetof(ResourcePackManagerView, geometry_hash) == 0x44, "ResourcePackManagerView.geometry_hash");

static inline ResourcePackManagerView *resource_pack_manager_view(void *manager) {
    return static_cast<ResourcePackManagerView *>(manager);
}

static inline void resource_pack_manager_set_group(void *manager, void **stack, ResourcePackGroup group, int reload,
                                                   int deduplicate) {
    reinterpret_cast<void (*)(void *, void **, int, int, int)>(SEAM_ResourcePackManager_setPackStack)(
        manager, stack, group, reload, deduplicate);
}

static inline void resource_pack_manager_reset_group(void *manager, ResourcePackGroup group, int reload) {
    reinterpret_cast<void (*)(void *, int, int)>(SEAM_ResourcePackManager_rebuildPackGroup)(manager, group, reload);
}

#endif
