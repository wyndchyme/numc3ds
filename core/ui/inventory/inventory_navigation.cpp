#include "inventory_navigation.h"
#include "inventory_slots.h"
#include "hook_manager.h"
#include "chest_layout.h"

namespace {
constexpr int grid_first = 200;
constexpr int grid_columns = 8;
constexpr int grid_slots = 24;
constexpr u32 previous_page = 0x2AC;
constexpr u32 next_page = 0x2B0;

struct CreativePageView {
    u8 reserved00[0x184];
    u8 category;
    u8 reserved185[0x62C - 0x185];
    const void *const *items_begin;
    const void *const *items_end;
    const void *const *items_capacity;
    int page;
    int last_page[10];
};

static_assert(offsetof(CreativePageView, page) == 0x638);
static_assert(offsetof(CreativePageView, last_page) == 0x63C);

struct ChestPageView {
    u8 reserved00[0x180];
    int inventory_row;
    int chest_row;
};

static_assert(offsetof(ChestPageView, inventory_row) == 0x180);
static_assert(offsetof(ChestPageView, chest_row) == 0x184);

constinit NuMC3DS_Hook grid_navigation_hook{}, previous_page_hook{}, next_page_hook{};

int visible_items(const CreativePageView &view) {
    if (!view.items_begin || !view.items_end || view.page < 0) {
        return 0;
    }
    const auto size = view.items_end - view.items_begin;
    if (view.page > size / grid_columns) {
        return 0;
    }
    const auto remaining = size - view.page * grid_columns;
    return remaining < grid_slots ? static_cast<int>(remaining) : grid_slots;
}

UiButtonView *grid_cell(void *screen, int index) {
    return inventory_focus_find(screen, grid_first + index);
}

void turn_page(void *screen, u32 offset) {
    reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(screen))[offset / sizeof(void *)])(screen);
}

[[gnu::naked]] void guard_grid_navigation() {
    asm volatile(
        "cmp r0, #0\n"
        "popeq {r4, r5, r6, pc}\n"
        "ldr r0, [r0, #0x78]\n"
        "sub r1, r0, #200\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_CreativeInventory_gridNavigationResume));
}

// a page can be opened by a touch button without a focused slot
[[gnu::naked]] void refresh_page_selection() {
    asm volatile(
        "cmp r0, #0\n"
        "popeq {r4, pc}\n"
        "ldr r1, [r0, #0x78]\n"
        "ldr r0, [r4]\n"
        "ldr r2, [r0, #0x208]\n"
        "mov r0, r4\n"
        "pop {r4, lr}\n"
        "bx r2\n");
}
}  // namespace

CreativeInventoryMove inventory_navigation_creative(void *screen, const UiButtonView *anchor, int direction) {
    if (!anchor || *static_cast<const u32 *>(screen) != SEAM_ContainerCreativeScreen_vtable ||
        (direction != 1 && direction != 2)) {
        return {};
    }
    const auto &view = *static_cast<const CreativePageView *>(screen);
    const int count = visible_items(view);
    const float x = anchor->element.x + anchor->element.width * 0.5f;
    const float y = anchor->element.y + anchor->element.height * 0.5f;
    if (direction == 2 && anchor->id >= INVENTORY_FIRST_PLAYER_SLOT &&
        anchor->id <= INVENTORY_LAST_HOTBAR_SLOT) {
        if (count == 0) {
            return {nullptr, true, true};
        }
        return {inventory_focus_next(screen, anchor, x, y, direction, grid_first, grid_first + count - 1), true, false};
    }

    const int index = anchor->id - grid_first;
    if (index < 0 || index >= grid_slots) {
        return {};
    }
    if (direction == 1) {
        if (index >= grid_columns && index - grid_columns < count) {
            return {grid_cell(screen, index - grid_columns), true, false};
        }
        if (view.page > 0) {
            turn_page(screen, previous_page);
            return {grid_cell(screen, index % grid_columns), true, false};
        }
        return {inventory_focus_next(screen, anchor, x, y, direction, INVENTORY_FIRST_PLAYER_SLOT,
                                     INVENTORY_LAST_HOTBAR_SLOT), true, false};
    }
    const int next_row = (index / grid_columns + 1) * grid_columns;
    if (next_row < count) {
        const int next = index + grid_columns;
        return {grid_cell(screen, next < count ? next : count - 1), true, false};
    }
    const unsigned group = static_cast<unsigned>(view.category) + 1;
    if (group < sizeof(view.last_page) / sizeof(view.last_page[0]) && view.page < view.last_page[group]) {
        turn_page(screen, next_page);
        const int new_count = visible_items(view);
        if (new_count > 0) {
            return {grid_cell(screen, index < new_count ? index : new_count - 1), true, false};
        }
    }
    return {nullptr, true, true};
}

UiButtonView *inventory_navigation_above_tabs(void *screen, float x, float y) {
    if (*static_cast<const u32 *>(screen) != SEAM_ContainerCreativeScreen_vtable) {
        return inventory_focus_next(screen, nullptr, x, y, 1);
    }
    const int count = visible_items(*static_cast<const CreativePageView *>(screen));
    if (!count) {
        return inventory_focus_next(screen, nullptr, x, y, 1, INVENTORY_FIRST_PLAYER_SLOT,
                                    INVENTORY_LAST_HOTBAR_SLOT);
    }
    const int last_row = (count - 1) / grid_columns * grid_columns;
    return inventory_focus_next(screen, nullptr, x, y, 1, grid_first + last_row, grid_first + count - 1);
}

int inventory_navigation_page(void *screen, const UiButtonView *anchor, int direction) {
    if (!anchor || (direction != 1 && direction != 2)) {
        return 0;
    }
    u32 vtable = *static_cast<const u32 *>(screen);
    if (vtable == SEAM_NewChestScreen_vtable) {
        if (chest_layout_active(screen)) {
            return 0; /* every slot is on screen, no pages */
        }
        if (inventory_slots_focused(screen) != anchor) {
            return 0;
        }
        const auto &view = *static_cast<const ChestPageView *>(screen);
        const int inventory_row = view.inventory_row;
        const int chest_row = view.chest_row;
        reinterpret_cast<int (*)(void *, int)>(SEAM_NewChestScreen_handlePagedSlotNavigation)(screen, direction - 1);
        return view.inventory_row != inventory_row || view.chest_row != chest_row;
    }
    if (vtable != SEAM_CraftingScreen_vtable) {
        return 0;
    }
    const int index = anchor->id - 300;
    if (index < 0 || index >= grid_slots ||
        (direction == 1 ? index >= grid_columns : index < grid_slots - grid_columns)) {
        return 0;
    }
    /* native pages advance one row and keep the selected cell */
    turn_page(screen, direction == 1 ? previous_page : next_page);
    return 1;
}

int inventory_navigation_install() {
    int result = hook_install_pair(&grid_navigation_hook, SEAM_CreativeInventory_gridNavigationControl,
                                   guard_grid_navigation, 0xE5900078u, 0xE24010C8u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&previous_page_hook, SEAM_CreativeInventory_previousPageSelection,
                               refresh_page_selection, 0xE5901078u, 0xE5940000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&next_page_hook, SEAM_CreativeInventory_nextPageSelection,
                             refresh_page_selection, 0xE5901078u, 0xE5940000u);
}
