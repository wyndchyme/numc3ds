#include "ui/framework/ui_types.h"
#include "inventory_slots.h"
#include "inventory_focus.h"
#include "hook_manager.h"

enum {
    SLOT_SET = 0x210,
    SLOT_GET = 0x218,
    SLOT_ACCEPTS_ITEM = 0x238,
    SLOT_CAPACITY = 0x23C,
    SLOT_CAN_TAKE = 0x240,
    BUTTON_HIT_TEST = 0x80,
    SELECT_CHILD_WIDGET = 0x200,
    NAVIGATION_NODE_OFFSET = 0xF4,
};

constinit static u32 focus_updates{};

struct InventoryFocusChange {
    void *screen;
    UiButtonView *previous;
    UiButtonView *button;
};

constinit static InventoryFocusChange *requested_focus{};

static void *method(void *object, u32 offset) {
    return (*static_cast<void ***>(object))[offset / sizeof(void *)];
}

void inventory_slots_read(void *screen, int id, InventoryStack *result) {
    /* the native return is a nontrivial C++ value: the hidden result pointer
       precedes this and the slot id in r0/r1/r2, it constructs result */
    (reinterpret_cast<void (*)(void *, void *, int)>(method(screen, SLOT_GET)))(result, screen, id);
}

int inventory_slots_can_take(void *screen, int id) {
    return (reinterpret_cast<int (*)(void *, int)>(method(screen, SLOT_CAN_TAKE)))(screen, id);
}

int inventory_slots_can_place(void *screen, int id, const InventoryStack *stack) {
    return (reinterpret_cast<int (*)(void *, int, const void *)>(method(screen, SLOT_ACCEPTS_ITEM)))(screen, id, stack);
}

u32 inventory_slots_capacity(void *screen, int id, const InventoryStack *stack, const InventoryStack *occupant) {
    return (reinterpret_cast<u32 (*)(void *, int, const void *, const void *)>(method(screen, SLOT_CAPACITY)))(
        screen, id, stack, occupant);
}

void inventory_slots_write(void *screen, int id, const InventoryStack *stack) {
    (reinterpret_cast<void (*)(void *, int, const void *)>(method(screen, SLOT_SET)))(screen, id, stack);
}

UiButtonView *inventory_slots_hit(void *screen, int x, int y) {
    for (u32 group = 0u; group < INVENTORY_CONTROL_GROUPS; group++) {
        const UiSharedVector *buttons = inventory_focus_controls(screen, group);
        for (const UiShared *entry = buttons->begin; entry != buttons->end; entry++) {
            UiButtonView *button = static_cast<UiButtonView *>(entry->object);
            if (!button || !button->element.active || !button->element.visible) {
                continue;
            }
            if ((reinterpret_cast<int (*)(void *, int, int)>(method(button, BUTTON_HIT_TEST)))(button, x, y)) {
                return button;
            }
        }
    }
    return nullptr;
}

UiButtonView *inventory_slots_focused(void *screen) {
    UiShared *node = *reinterpret_cast<UiShared **>(static_cast<u8 *>(screen) + NAVIGATION_NODE_OFFSET);
    if (!node || !node->control || !(reinterpret_cast<int (*)(void *)>(SEAM_SharedOwner_isAlive))(node->control)) {
        return nullptr;
    }
    return static_cast<UiButtonView *>(node->object);
}

static void apply_focus(void *screen, UiButtonView *previous, UiButtonView *button) {
    if (previous) {
        (reinterpret_cast<void (*)(void *, int)>(SEAM_GuiElement_setSelected))(previous, 0);
    }
    if (button) {
        /* the crafting handler reuses this reference to select a recipe after crafting */
        if (*static_cast<const u32 *>(screen) != SEAM_CraftingScreen_vtable ||
            inventory_slots_is_catalogue(screen, button->id)) {
            auto *node =
                (reinterpret_cast<UiShared *(*)(void *, const int *)>(SEAM_BaseSurvivalScreen_container_findOrInsert))(
                    static_cast<u8 *>((static_cast<UiContainerInventoryScreenView *>(screen))->navigation_storage),
                    &button->id);
            if (node && node->object == button && node->control) {
                *reinterpret_cast<UiShared **>(static_cast<u8 *>(screen) + NAVIGATION_NODE_OFFSET) = node;
            }
        }
        (reinterpret_cast<void (*)(void *, int)>(SEAM_GuiElement_setSelected))(button, 1);
        if (button->id < 999 && !inventory_focus_is_tab(screen, button)) {
            (reinterpret_cast<void (*)(void *, int)>(method(screen, 0x208)))(screen, button->id);
        }
    }
}

bool inventory_slots_apply_requested_focus(void *screen) {
    if (!requested_focus || requested_focus->screen != screen) {
        return false;
    }
    InventoryFocusChange *change = requested_focus;
    requested_focus = nullptr;
    apply_focus(screen, change->previous, change->button);
    return true;
}

void inventory_slots_focus(void *screen, UiButtonView *previous, UiButtonView *button) {
    if (previous == button && (!button || button->element.selected)) {
        return;
    }
    ++focus_updates;
    if (button) {
        // Screen overrides build previews around the base selection change
        InventoryFocusChange change{screen, previous, button};
        InventoryFocusChange *parent = requested_focus;
        requested_focus = &change;
        (reinterpret_cast<void (*)(void *, int)>(method(screen, SELECT_CHILD_WIDGET)))(screen, 0);
        requested_focus = parent;
    } else {
        apply_focus(screen, previous, nullptr);
    }
    --focus_updates;
}

int inventory_slots_updating_focus() {
    return focus_updates != 0;
}

int inventory_slots_is_catalogue(void *screen, int id) {
    u32 vtable = *static_cast<const u32 *>(screen);
    return (vtable == SEAM_ContainerCreativeScreen_vtable && id >= 200 && id < 224) ||
           (vtable == SEAM_CraftingScreen_vtable && id >= 300 && id < 324);
}

namespace {

constinit NuMC3DS_Hook transfer_count_hook{};
constinit NuMC3DS_Hook place_count_hook{};
constinit NuMC3DS_Hook move_destination_hook{};

// a hopper can change the selected slot before the transfer takes its source snapshot
[[gnu::naked]] void clamp_transfer_count() {
    asm volatile("ldrb ip, [sp, #0x30]\n"
                 "cmp r5, ip\n"
                 "movhi r5, ip\n"
                 "cmp r5, #0\n"
                 "add r9, sp, #0x30\n"
                 "ldr pc, =%c0\n"
                 :
                 : "i"(SEAM_ContainerScreen_transferCountResume));
}

[[gnu::naked]] void clamp_placement_count() {
    asm volatile("cmp r5, r0\n"
                 "movhi r5, r0\n"
                 "cmp r5, #0\n"
                 "ldreq pc, =%c0\n"
                 "cmp fp, r5\n"
                 "mov r8, r9\n"
                 "ldr pc, =%c1\n"
                 :
                 : "i"(SEAM_ContainerScreen_placeDestroySource), "i"(SEAM_ContainerScreen_placeCountResume));
}

// Validate the destination against the same stack the native move will write
[[gnu::naked]] void check_move_destination() {
    asm volatile("ldr r3, [r4]\n"
                 "ldr r3, [r3, #%c0]\n"
                 "mov r0, r4\n"
                 "mov r1, r5\n"
                 "mov r2, sp\n"
                 "blx r3\n"
                 "cmp r0, #0\n"
                 "beq 1f\n"
                 "mov r1, sp\n"
                 "add r0, sp, #0x60\n"
                 "ldr pc, =%c1\n"
                 "1: mov r0, sp\n"
                 "ldr ip, =%c2\n"
                 "blx ip\n"
                 "add sp, sp, #0x90\n"
                 "mov r0, #0\n"
                 "pop {r4, r5, r6, pc}\n"
                 :
                 : "i"(SLOT_ACCEPTS_ITEM), "i"(SEAM_ContainerScreen_moveDestinationResume), "i"(SEAM_ItemInstance_dtor));
}

}  // namespace

int inventory_slots_install() {
    int result = hook_install_pair(&transfer_count_hook, SEAM_ContainerScreen_transferCountCheck, clamp_transfer_count,
                                   0xE3550000u, 0xE28D9030u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&place_count_hook, SEAM_ContainerScreen_placeCountCheck, clamp_placement_count,
                               0xE15B0005u, 0xE1A08009u);
    if (result) {
        return result;
    }
    return hook_install_pair(&move_destination_hook, SEAM_ContainerScreen_moveDestinationCheck, check_move_destination,
                             0xE1A0100Du, 0xE28D0060u);
}
