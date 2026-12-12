#include "ui/framework/ui_types.h"
#include "ui/framework/ui_runtime.h"
#include "ui/framework/ui_localize.h"
#include "chest_layout.h"
#include "inventory_session.h"
#include "inventory_slots.h"
#include "inventory_stack.h"
#include "seams.h"
#include "hook_manager.h"
#include "ui/framework/ui_screen_vtables.h"
#include "../../settings/video_settings.h"
#include "../../settings/gui_layout.h"
#include "../../commands/command_item_name.h"

enum {
    CHEST_FIRST_SLOT = 500,
    COLUMNS = 9,
    CLOSING_FLAG = 0xA4,      /* byte the shared container render checks first */
    PAGE_LIMIT = 0x188,       /* last scroll row of the native chest view: 4 small, 13 large */
    VTBL_BUSY = 0x1B8,        /* the shared render skips the screen while this is nonzero */
    VTBL_READY = 0x1C0,       /* and while this is zero */
    LABEL_COMPONENT_WORD = 2,
    LABEL_FONT_WORD = 0x19,
    LABEL_TEXT_WORD = 0x31,   /* the container name: the chest's CustomName, else Chest / Large Chest */
    TOP_WIDTH = 400,
    BOTTOM_WIDTH = 320,
    SCREEN_HEIGHT = 240,
    SLOT = 34,                /* a 32 pixel item (GUI scale 2) with a one-pixel bevel each side */
    PAD = 7,
    TITLE = 24,
    HOTBAR_GAP = 8,
    PANEL_BOTTOM = 8,
};

using DrawItem = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, const void *, int, int, float, float);
using DrawDurability = void (*)(void *, const void *, int, int, int);
using DrawCount = void (*)(void *, const void *, int, int, u32);
using DrawString = void (*)(void *, void *, const void *, int, int, const Color *, int);

/* vanilla container colours */
static constexpr Color panel = {198 / 255.f, 198 / 255.f, 198 / 255.f, 1};
static constexpr Color outline = {0, 0, 0, 1};
static constexpr Color light = {1, 1, 1, 1};
static constexpr Color shadow = {85 / 255.f, 85 / 255.f, 85 / 255.f, 1};
static constexpr Color slot_fill = {139 / 255.f, 139 / 255.f, 139 / 255.f, 1};
static constexpr Color slot_dark = {55 / 255.f, 55 / 255.f, 55 / 255.f, 1};
static constexpr Color hover = {1, 1, 1, 0.5f};
static constexpr Color title = {64 / 255.f, 64 / 255.f, 64 / 255.f, 1};
/* Java's item tooltip: near-black purple box, purple gradient border, white text */
static constexpr Color tooltip_fill = {16 / 255.f, 0, 16 / 255.f, 0xF0 / 255.f};
static constexpr Color tooltip_border_top = {80 / 255.f, 0, 1, 0x50 / 255.f};
static constexpr Color tooltip_border_bottom = {40 / 255.f, 0, 127 / 255.f, 0x50 / 255.f};
static constexpr Color tooltip_white = {1, 1, 1, 1};

constinit static UiCachedText inventory_title{};
constinit static UiCachedText tooltip_text{};

struct Panel {
    int x, y, width, height;
};

static int method_int(void *object, u32 offset) {
    return (reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(object))[offset / sizeof(void *)]))(object);
}

static int chest_slots(const void *screen) {
    int limit = *reinterpret_cast<const int *>(static_cast<const u8 *>(screen) + PAGE_LIMIT);
    return (limit + 5) * 3 > 27 ? 54 : 27;
}

/* NewChestScreen +0xF4: weak ref to the block entity, checked like the lock helper at 0x119d4c */
constexpr u32 CHEST_BLOCK_ENTITY_REF = 0xF4;

static int chest_block_entity_alive(const void *screen) {
    const u8 *ref = *reinterpret_cast<u8 *const *>(static_cast<const u8 *>(screen) + CHEST_BLOCK_ENTITY_REF);
    const u8 *control = ref ? *reinterpret_cast<u8 *const *>(ref + 4) : nullptr;
    return control && control[8] && *reinterpret_cast<const s32 *>(control + 4) > 0 &&
           *reinterpret_cast<const s32 *>(control) > 0 && *reinterpret_cast<void *const *>(ref);
}

static int is_chest_screen(const void *screen) {
    return screen && *static_cast<const u32 *>(screen) == SEAM_NewChestScreen_vtable;
}

constinit static NuMC3DS_Hook paged_navigation_hook{};
constinit static const void *seen_alive{};
constinit static const void *orphan_closed{};

int chest_layout_close_if_orphaned(void *screen) {
    if (!is_chest_screen(screen)) {
        return 0;
    }
    if (chest_block_entity_alive(screen)) {
        seen_alive = screen;
        if (orphan_closed == screen) {
            orphan_closed = nullptr; /* a new chest screen at the same address */
        }
        return 0;
    }
    /* not while the screen is still opening */
    if (seen_alive != screen) {
        return 0;
    }
    /* pop once, or the screen below goes too */
    if (orphan_closed != screen) {
        orphan_closed = screen;
        ui_screen_close(screen);
    }
    return 1;
}

/* the native navigation reads through null when the block entity expired */
static int on_paged_navigation(void *screen, int forward) {
    if (is_chest_screen(screen) && !chest_block_entity_alive(screen)) {
        return 0;
    }
    return reinterpret_cast<int (*)(void *, int)>(paged_navigation_hook.trampoline)(screen, forward);
}

int chest_layout_install() {
    return hook_install_pair(&paged_navigation_hook, SEAM_NewChestScreen_handlePagedSlotNavigation,
                             on_paged_navigation, 0xE92D4FF0u, 0xE1A04000u);
}

int chest_layout_active(const void *screen) {
    return screen && *static_cast<const u32 *>(screen) == SEAM_NewChestScreen_vtable &&
           gui_layout_effective() == VIDEO_GUI_NUMC3DS;
}

void chest_layout_bounds(const void *screen, float *left, float *top, float *right, float *bottom) {
    const UiScreenView *view = static_cast<const UiScreenView *>(screen);
    *left = 0.f;
    *top = 0.f;
    *right = static_cast<float>(view->width);
    *bottom = static_cast<float>(view->height);
    if (chest_layout_active(screen)) {
        *left = -static_cast<float>(CHEST_LAYOUT_TOP_OFFSET_X);
        *top = -static_cast<float>(CHEST_LAYOUT_TOP_OFFSET_Y);
        *right = static_cast<float>(TOP_WIDTH - CHEST_LAYOUT_TOP_OFFSET_X);
    }
}

/* panels in their own screen's pixels */
static Panel chest_panel(int slots) {
    const int width = COLUMNS * SLOT + 2 * PAD;
    const int height = TITLE + slots / COLUMNS * SLOT + PANEL_BOTTOM;
    return {(TOP_WIDTH - width) / 2, (SCREEN_HEIGHT - height) / 2, width, height};
}

static Panel inventory_panel() {
    const int width = COLUMNS * SLOT + 2 * PAD;
    const int height = TITLE + SLOT + HOTBAR_GAP + 3 * SLOT + PANEL_BOTTOM;
    return {(BOTTOM_WIDTH - width) / 2, (SCREEN_HEIGHT - height) / 2, width, height};
}

/* top-left of a slot in its own screen's pixels; ids 9..17 hotbar, 18..44 rows, 500.. chest */
static void slot_position(int id, const Panel &chest, const Panel &inventory, int *x, int *y) {
    if (id >= CHEST_FIRST_SLOT) {
        const int index = id - CHEST_FIRST_SLOT;
        *x = chest.x + PAD + index % COLUMNS * SLOT;
        *y = chest.y + TITLE + index / COLUMNS * SLOT;
    } else if (id <= INVENTORY_LAST_HOTBAR_SLOT) {
        *x = inventory.x + PAD + (id - INVENTORY_FIRST_PLAYER_SLOT) * SLOT;
        *y = inventory.y + TITLE;
    } else {
        const int index = id - INVENTORY_LAST_HOTBAR_SLOT - 1;
        *x = inventory.x + PAD + index % COLUMNS * SLOT;
        *y = inventory.y + TITLE + SLOT + HOTBAR_GAP + index / COLUMNS * SLOT;
    }
}

static int is_layout_slot(int id, int slots) {
    return (id >= INVENTORY_FIRST_PLAYER_SLOT && id <= INVENTORY_LAST_PLAYER_SLOT) ||
           (id >= CHEST_FIRST_SLOT && id < CHEST_FIRST_SLOT + slots);
}

/* every frame: the native page logic hides and moves slots, put them all where the layout draws them */
static void apply_layout(void *screen, int slots) {
    const Panel chest = chest_panel(slots);
    const Panel inventory = inventory_panel();
    UiScreenView *view = static_cast<UiScreenView *>(screen);
    UiSharedVector *groups[] = {&view->tabs, &view->buttons};
    for (UiSharedVector *group : groups) {
        for (UiShared *entry = group->begin; entry != group->end; entry++) {
            UiButtonView *button = static_cast<UiButtonView *>(entry->object);
            if (!button) {
                continue;
            }
            UiElementView &element = button->element;
            if (!is_layout_slot(button->id, slots)) {
                element.visible = 0; /* page arrows and headers belong to the native layout */
                element.active = 0;
                continue;
            }
            int x, y;
            slot_position(button->id, chest, inventory, &x, &y);
            if (button->id >= CHEST_FIRST_SLOT) {
                x -= CHEST_LAYOUT_TOP_OFFSET_X;
                y -= CHEST_LAYOUT_TOP_OFFSET_Y;
            }
            element.x = x;
            element.y = y;
            element.width = SLOT;
            element.height = SLOT;
            element.visible = 1;
            element.active = 1;
        }
    }
}

static void rect(void *screen, int x, int y, int w, int h, const Color *color) {
    ui_fill(screen, x, y, x + w, y + h, color);
}

/* the rounded, bevelled panel of the Java container screens, at two pixels per texel */
static void draw_panel(void *screen, const Panel &p) {
    const int x = p.x, y = p.y, w = p.width, h = p.height;
    rect(screen, x + 2, y, w - 4, 2, &outline);
    rect(screen, x + 2, y + h - 2, w - 4, 2, &outline);
    rect(screen, x, y + 2, 2, h - 4, &outline);
    rect(screen, x + w - 2, y + 2, 2, h - 4, &outline);
    rect(screen, x + 2, y + 2, w - 4, h - 4, &panel);
    rect(screen, x + 2, y + 2, w - 6, 4, &light);
    rect(screen, x + 2, y + 2, 4, h - 6, &light);
    rect(screen, x + 6, y + h - 6, w - 8, 4, &shadow);
    rect(screen, x + w - 6, y + 6, 4, h - 8, &shadow);
    rect(screen, x + 4, y + 4, 2, 2, &panel);
    rect(screen, x + w - 6, y + h - 6, 2, 2, &shadow);
    rect(screen, x + w - 6, y + 2, 4, 4, &panel);
    rect(screen, x + 2, y + h - 6, 4, 4, &panel);
}

static void draw_slot(void *screen, int id, int x, int y, int hovered) {
    rect(screen, x, y, SLOT, SLOT, &slot_fill);
    rect(screen, x, y, SLOT - 1, 1, &slot_dark);
    rect(screen, x, y, 1, SLOT - 1, &slot_dark);
    rect(screen, x + 1, y + SLOT - 1, SLOT - 1, 1, &light);
    rect(screen, x + SLOT - 1, y + 1, 1, SLOT - 1, &light);
    InventoryStack stack;
    inventory_slots_read(screen, id, &stack);
    if (u32 count = inventory_stack_count(&stack)) {
        void *renderer = (static_cast<UiContainerInventoryScreenView *>(screen))->item_renderer;
        void *player = (static_cast<UiContainerInventoryScreenView *>(screen))->player;
        (reinterpret_cast<DrawItem>(SEAM_ItemRenderer_renderGuiItem))(renderer, player, &stack, x + 1, y + 1, 1.f, 2.f);
        (reinterpret_cast<DrawDurability>(SEAM_InventoryRenderer_renderDurability))(renderer, &stack, x + 1, y + 1, 0);
        (reinterpret_cast<DrawCount>(SEAM_InventoryRenderer_renderCount))(renderer, &stack, x + 1, y + 1, count);
    }
    inventory_stack_destroy(&stack);
    if (hovered) {
        rect(screen, x + 1, y + 1, SLOT - 2, SLOT - 2, &hover);
    }
}

static void draw_top(void *screen, int slots, int hovered) {
    const Panel chest = chest_panel(slots);
    draw_panel(screen, chest);
    int *words = static_cast<int *>(screen);
    (reinterpret_cast<DrawString>(SEAM_GuiComponent_drawString))(words + LABEL_COMPONENT_WORD,
                                                                 reinterpret_cast<void *>(words[LABEL_FONT_WORD]),
                                                                 words + LABEL_TEXT_WORD, chest.x + 2 * PAD,
                                                                 chest.y + 9, &title, 0);
    const Panel inventory = inventory_panel();
    for (int id = CHEST_FIRST_SLOT; id < CHEST_FIRST_SLOT + slots; id++) {
        int x, y;
        slot_position(id, chest, inventory, &x, &y);
        draw_slot(screen, id, x, y, id == hovered);
    }
}

static void draw_bottom(void *screen, int slots, int hovered) {
    const Panel chest = chest_panel(slots);
    const Panel inventory = inventory_panel();
    /* the HUD (hotbar, map, buttons) is still drawn on this screen, cover it like the native chest screen did */
    (reinterpret_cast<void (*)(void *, unsigned)>(SEAM_Screen_renderBackground))(screen, UI_SCREEN_BOTTOM);
    draw_panel(screen, inventory);
    char label[64];
    ui_localized_label(label, sizeof(label), "container.inventory", "Inventory");
    ui_cached_text_set(screen, &inventory_title, label);
    ui_cached_text_draw(screen, &inventory_title, static_cast<float>(inventory.x + 2 * PAD),
                        static_cast<float>(inventory.y + 9), 0.f, &title);
    for (int id = INVENTORY_FIRST_PLAYER_SLOT; id <= INVENTORY_LAST_PLAYER_SLOT; id++) {
        int x, y;
        slot_position(id, chest, inventory, &x, &y);
        draw_slot(screen, id, x, y, id == hovered);
    }
}

/* the hovered stack's name next to the cursor, on whichever screen the cursor is */
static void draw_tooltip(void *screen, unsigned mask, int hovered) {
    float pointer_x, pointer_y;
    int carrying;
    if (hovered < 0 || !inventory_session_pointer(screen, &pointer_x, &pointer_y, &carrying) || carrying) {
        return;
    }
    const bool on_top = pointer_y < 0.f;
    if (!(mask & (on_top ? UI_SCREEN_TOP : UI_SCREEN_BOTTOM))) {
        return;
    }
    InventoryStack stack;
    inventory_slots_read(screen, hovered, &stack);
    char name[152];
    const bool named = inventory_stack_count(&stack) && command_item_display_name(&stack, name, sizeof(name)) && name[0];
    inventory_stack_destroy(&stack);
    if (!named) {
        return;
    }
    ui_cached_text_set(screen, &tooltip_text, name);
    const int width = ui_cached_text_width_scaled(screen, &tooltip_text, 1.f);
    const int text_height = 9;
    const int screen_width = on_top ? TOP_WIDTH : BOTTOM_WIDTH;
    int x = static_cast<int>(pointer_x) + (on_top ? CHEST_LAYOUT_TOP_OFFSET_X : 0) + 12;
    int y = static_cast<int>(pointer_y) + (on_top ? CHEST_LAYOUT_TOP_OFFSET_Y : 0) - 12;
    if (x + width + 4 > screen_width) {
        x = screen_width - width - 4;
    }
    if (x < 4) {
        x = 4;
    }
    if (y < 4) {
        y = 4;
    }
    if (y + text_height + 4 > SCREEN_HEIGHT) {
        y = SCREEN_HEIGHT - text_height - 4;
    }
    const int left = x - 3, top = y - 3, right = x + width + 3, bottom = y + text_height + 3;
    ui_fill(screen, left, top - 1, right, top, &tooltip_fill);
    ui_fill(screen, left, bottom, right, bottom + 1, &tooltip_fill);
    ui_fill(screen, left - 1, top, right + 1, bottom, &tooltip_fill);
    const int middle = (top + bottom) / 2;
    ui_fill(screen, left, top, right, top + 1, &tooltip_border_top);
    ui_fill(screen, left, bottom - 1, right, bottom, &tooltip_border_bottom);
    ui_fill(screen, left, top + 1, left + 1, middle, &tooltip_border_top);
    ui_fill(screen, right - 1, top + 1, right, middle, &tooltip_border_top);
    ui_fill(screen, left, middle, left + 1, bottom - 1, &tooltip_border_bottom);
    ui_fill(screen, right - 1, middle, right, bottom - 1, &tooltip_border_bottom);
    ui_cached_text_draw(screen, &tooltip_text, static_cast<float>(x), static_cast<float>(y), 1.f, &tooltip_white);
}

int chest_layout_render(void *screen, unsigned mask) {
    if (!chest_layout_active(screen)) {
        return 0;
    }
    if (static_cast<const u8 *>(screen)[CLOSING_FLAG] || method_int(screen, VTBL_BUSY) ||
        !method_int(screen, VTBL_READY)) {
        return 1; /* the native pass would draw nothing now either */
    }
    const int slots = chest_slots(screen);
    apply_layout(screen, slots);
    inventory_session_frame(screen, mask);
    int hovered = -1;
    if (!inventory_session_hover(screen, &hovered)) {
        hovered = -1;
    }
    if (mask & UI_SCREEN_TOP) {
        draw_top(screen, slots, hovered);
    }
    if (mask & UI_SCREEN_BOTTOM) {
        draw_bottom(screen, slots, hovered);
    }
    inventory_session_render(screen, mask);
    draw_tooltip(screen, mask, hovered);
    return 1;
}
