#include "item/item_instance_view.h"

#include "ui_types.h"
#include "entity/equipment_view.h"
#include "../../../diagnostics/messages.h"
#include "offhand_inventory_ui.h"
#include "internal.h"
#include "state.h"

constinit static NuMC3DS_Hook state_mob_get_armor_slot{};
constinit static NuMC3DS_Hook state_container_inventory_screen_set_item_slot{};
constinit static NuMC3DS_Hook state_container_inventory_screen_setup_navigation{};

constinit static NuMC3DS_Hook s_container_inventory_screen_get_item{};
constinit static NuMC3DS_Hook s_container_inventory_screen_is_valid_slot{};
constinit static NuMC3DS_Hook s_container_inventory_screen_get_max_stack_size_for_slot{};

using GetArmorSlotFn = void *(*)(void *, int);
using SetItemSlotFn = void (*)(void *, int, const void *);
using SetOffhandSlotFn = void (*)(void *, const void *);
using ClearSelectionFn = void (*)(void *, int);
using GetNavNodeFn = void *(*)(void *, const int *);
using SetupNavFn = void (*)(void *);
using GetItemFn = void (*)(void *, void *, int);
using IsValidSlotFn = int (*)(void *, int);
using GetMaxStackFn = int (*)(void *, int, const void *, const void *);
using ItemIsNullFn = int (*)(const void *);
using ItemCopyCtorFn = void *(*)(void *, const void *);
using ItemCtorFn = void *(*)(void *);
using ItemGetMaxStackSizeFn = unsigned char (*)(const void *);
using CanStackFn = int (*)(const void *, const void *);

static void *on_mob_get_armor_slot(void *mob, int slot) {
    if (slot == 4) {
        return mob_offhand_item(mob);
    }
    return (reinterpret_cast<GetArmorSlotFn>(state_mob_get_armor_slot.trampoline))(mob, slot);
}

static void on_container_inventory_screen_set_item_slot(void *screen, int button_id, const void *item) {
    if (button_id == 104) {
        void *player = (static_cast<UiContainerInventoryScreenView *>(screen))->player;
        if (player) {
            void *ui_ctrl = (static_cast<UiScreenView *>(screen))->game;
            if (ui_ctrl) {
                UiInventorySelectionView *selection = static_cast<UiInventorySelectionView *>(
                    (static_cast<UiGameInventoryView *>(ui_ctrl))->inventory_selection);
                if (selection && selection->selected_slot == 104) {
                    (reinterpret_cast<ClearSelectionFn>(SEAM_ClearSelection))(selection, -1);
                }
            }
            (reinterpret_cast<SetOffhandSlotFn>(SEAM_LocalPlayer_setOffhandSlot))(player, item);
        }
        return;
    }
    (reinterpret_cast<SetItemSlotFn>(state_container_inventory_screen_set_item_slot.trampoline))(screen, button_id,
                                                                                                 item);
}

static void on_container_inventory_screen_get_item(void *ret, void *screen, int button_id) {
    if (button_id == 104) {
        void *player = (static_cast<UiContainerInventoryScreenView *>(screen))->player;
        if (player) {
            void *offhand_item = mob_offhand_item(player);
            if (offhand_item && !(reinterpret_cast<ItemIsNullFn>(SEAM_ItemInstance_isNull))(offhand_item)) {
                (reinterpret_cast<ItemCopyCtorFn>(SEAM_ItemInstance_copyCtor))(ret, offhand_item);
                return;
            }
        }
        (reinterpret_cast<ItemCtorFn>(SEAM_ItemInstance_defaultCtor))(ret);
        return;
    }
    (reinterpret_cast<GetItemFn>(s_container_inventory_screen_get_item.trampoline))(ret, screen, button_id);
}

static int on_container_inventory_screen_is_valid_slot(void *screen, int button_id) {
    if (button_id == 104) {
        return 1;
    }
    return (reinterpret_cast<IsValidSlotFn>(s_container_inventory_screen_is_valid_slot.trampoline))(screen, button_id);
}

static int on_container_inventory_screen_get_max_stack_size_for_slot(void *screen, int button_id, const void *src_item,
                                                                     const void *dest_item) {
    if (button_id == 104) {
        const auto *source = static_cast<const ItemInstanceView *>(src_item);
        if (!item_instance_allows_offhand(source) ||
            (reinterpret_cast<ItemIsNullFn>(SEAM_ItemInstance_isNull))(source)) {
            return 0;
        }
        const int maximum = reinterpret_cast<ItemGetMaxStackSizeFn>(SEAM_ItemInstance_getMaxStackSize)(source);
        const auto *destination = static_cast<const ItemInstanceView *>(dest_item);
        if (destination && !(reinterpret_cast<ItemIsNullFn>(SEAM_ItemInstance_isNull))(destination) &&
            (reinterpret_cast<CanStackFn>(SEAM_ItemInstance_canStackWith))(destination, source)) {
            const int remaining = maximum - destination->count - source->count;
            return remaining > 0 ? remaining : 0;
        }
        return maximum;
    }
    return (reinterpret_cast<GetMaxStackFn>(s_container_inventory_screen_get_max_stack_size_for_slot.trampoline))(
        screen, button_id, src_item, dest_item);
}

static void on_container_inventory_screen_setup_navigation(void *screen) {
    (reinterpret_cast<SetupNavFn>(state_container_inventory_screen_setup_navigation.trampoline))(screen);

    void *nav_map = (static_cast<UiContainerInventoryScreenView *>(screen))->navigation_storage;
    GetNavNodeFn get_node = reinterpret_cast<GetNavNodeFn>(SEAM_BaseSurvivalScreen_container_findOrInsert);

    int k100 = 100;
    int k103 = 103;
    int k104 = 104;
    int k15 = 15;
    int k24 = 24;

    UiInventoryNavigationNodeView *n100 = static_cast<UiInventoryNavigationNodeView *>(get_node(nav_map, &k100));
    UiInventoryNavigationNodeView *n103 = static_cast<UiInventoryNavigationNodeView *>(get_node(nav_map, &k103));
    UiInventoryNavigationNodeView *n104 = static_cast<UiInventoryNavigationNodeView *>(get_node(nav_map, &k104));
    UiInventoryNavigationNodeView *n15 = static_cast<UiInventoryNavigationNodeView *>(get_node(nav_map, &k15));
    UiInventoryNavigationNodeView *n24 = static_cast<UiInventoryNavigationNodeView *>(get_node(nav_map, &k24));

    if (n104 && n103 && n100 && n15 && n24) {
        n104->up = n15;
        n104->down = n24;
        n104->left = n103;
        n104->right = n100;
        n103->right = n104;
        n100->left = n104;
        n15->down = n104;
        n24->up = n104;
    }
}

int offhand_inventory_ui_install_hooks() {
    NuMC3DS_Hook *hook = &state_mob_get_armor_slot;
    hook->target = SEAM_Mob_getArmorSlot;
    hook->replacement = reinterpret_cast<u32>(on_mob_get_armor_slot);
    hook->expected[0] = 0xE0811081u;
    hook->expected[1] = 0xE0800201u;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_UI_OFFHAND_GETARMORSLOT_HOOK_FAILED);
        return -35;
    }

    hook = &state_container_inventory_screen_set_item_slot;
    hook->target = SEAM_ContainerInventoryScreen_setItemSlot;
    hook->replacement = reinterpret_cast<u32>(on_container_inventory_screen_set_item_slot);
    hook->expected[0] = 0xE92D4070u;
    hook->expected[1] = 0xE1A05000u;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_UI_OFFHAND_SETITEMSLOT_HOOK_FAILED);
        return -36;
    }

    hook = &state_container_inventory_screen_setup_navigation;
    hook->target = SEAM_ContainerInventoryScreen_setupNavigation;
    hook->replacement = reinterpret_cast<u32>(on_container_inventory_screen_setup_navigation);
    hook->expected[0] = 0xE92D4FF0u;
    hook->expected[1] = 0xE24DD02Cu;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_UI_OFFHAND_SETUPNAV_HOOK_FAILED);
        return -37;
    }

    hook = &s_container_inventory_screen_get_item;
    hook->target = SEAM_ContainerInventoryScreen_getItem;
    hook->replacement = reinterpret_cast<u32>(on_container_inventory_screen_get_item);
    hook->expected[0] = 0xE92D4010u;
    hook->expected[1] = 0xE1A04000u;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_UI_OFFHAND_GETITEM_HOOK_FAILED);
        return -38;
    }

    hook = &s_container_inventory_screen_is_valid_slot;
    hook->target = SEAM_ContainerInventoryScreen_isValidSlot;
    hook->replacement = reinterpret_cast<u32>(on_container_inventory_screen_is_valid_slot);
    hook->expected[0] = 0xE92D4010u;
    hook->expected[1] = 0xE1A04001u;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_UI_OFFHAND_ISVALIDSLOT_HOOK_FAILED);
        return -39;
    }

    hook = &s_container_inventory_screen_get_max_stack_size_for_slot;
    hook->target = SEAM_ContainerInventoryScreen_getMaxStackSizeForSlot;
    hook->replacement = reinterpret_cast<u32>(on_container_inventory_screen_get_max_stack_size_for_slot);
    hook->expected[0] = 0xE92D41F0u;
    hook->expected[1] = 0xE1A05000u;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_UI_OFFHAND_GETMAXSTACK_HOOK_FAILED);
        return -40;
    }

    return 0;
}
