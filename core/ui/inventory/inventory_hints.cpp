#include "../../resource_lifecycle.h"
#include "inventory_hints.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "ui_controls.h"
#include "state.h"

enum { TAKE_ALL, PLACE_ALL, EXIT, QUICK_MOVE, TAKE_HALF, PLACE_ONE, CLEAR_HOTBAR, DROP_ITEM };
enum {
    GLYPH_AND_GAP_WIDTH = 17,
    STRIP_HEIGHT = 36,
    PRIMARY_BASELINE_FROM_BOTTOM = 34,
    SECONDARY_BASELINE_FROM_BOTTOM = 16,
};

static const char *const keys[INVENTORY_HINT_COUNT] = {
    "controller.buttonTip.take.all",         "controller.buttonTip.place.all", "controller.buttonTip.exit",
    "controller.buttonTip.quick.move",       "controller.buttonTip.take.half", "controller.buttonTip.place.one",
    "controller.buttonTip.clearHotbar",
    "key.drop",
};

void inventory_hints_init(InventoryHints *hints) {
    zero(hints, sizeof(*hints));
    hints->resource_epoch = ~0u;
}

void inventory_hints_destroy(InventoryHints *hints) {
    for (u32 i = 0; i < INVENTORY_HINT_COUNT; i++) {
        if (hints->keys[i]) {
            ui_seam_string_destroy(&hints->keys[i]);
        }
    }
    inventory_hints_init(hints);
}

static void prepare(InventoryHints *hints, void *screen) {
    if (hints->resource_epoch == resource_lifecycle_epoch()) {
        return;
    }
    inventory_hints_destroy(hints);
    void *font = ui_screen_font(screen);
    for (u32 i = 0; i < INVENTORY_HINT_COUNT; i++) {
        u32 localized = 0;
        ui_seam_string_init(&hints->keys[i], keys[i]);
        (reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get))(&localized, &hints->keys[i], nullptr);
        hints->widths[i] = ui_seam_text_width(font, &localized, 1.f) + GLYPH_AND_GAP_WIDTH;
        ui_seam_string_destroy(&localized);
    }
    hints->resource_epoch = resource_lifecycle_epoch();
}

static int wider(int a, int b) {
    return a > b ? a : b;
}

static void draw(const InventoryHints *hints, void *screen, int key, int button, int x, int y) {
    using RenderTip = void (*)(void *, int, int, int, const void *);
    (reinterpret_cast<RenderTip>(SEAM_Screen_renderButtonTip))((static_cast<UiScreenView *>(screen))->render_context, x,
                                                               y, button, &hints->keys[key]);
}

void inventory_hints_draw(InventoryHints *hints, void *screen, int carrying, int can_quick_move, bool clear_hotbar,
                          bool drop_target) {
    static constexpr Color background = {0.f, 0.f, 0.f, 80.f / 255.f};
    if (!ui_resources_ready()) {
        return;
    }
    prepare(hints, screen);
    const int *width = hints->widths;
    int primary_width = wider(wider(width[TAKE_ALL], width[PLACE_ALL]), width[DROP_ITEM]);
    int secondary_width = wider(width[TAKE_HALF], width[PLACE_ONE]);
    int first = (UI_SCREEN_TOP_WIDTH - primary_width - width[EXIT]) / 2;
    int quick = clear_hotbar ? CLEAR_HOTBAR : QUICK_MOVE;
    int quick_width = can_quick_move || clear_hotbar ? width[quick] : 0;
    int second = (UI_SCREEN_TOP_WIDTH - quick_width - secondary_width) / 2;
    ui_fill(screen, 0, static_cast<int>(UI_SCREEN_HEIGHT) - static_cast<int>(STRIP_HEIGHT), UI_SCREEN_TOP_WIDTH,
            UI_SCREEN_HEIGHT, &background);
    int primary = carrying ? PLACE_ALL : TAKE_ALL;
    if (drop_target) {
        primary = DROP_ITEM;
    }
    draw(hints, screen, primary, 0, first,
         static_cast<int>(UI_SCREEN_HEIGHT) - static_cast<int>(PRIMARY_BASELINE_FROM_BOTTOM));
    draw(hints, screen, EXIT, 1, first + primary_width,
         static_cast<int>(UI_SCREEN_HEIGHT) - static_cast<int>(PRIMARY_BASELINE_FROM_BOTTOM));
    if (drop_target) {
        return;
    }
    if (can_quick_move || clear_hotbar) {
        draw(hints, screen, quick, 2, second,
             static_cast<int>(UI_SCREEN_HEIGHT) - static_cast<int>(SECONDARY_BASELINE_FROM_BOTTOM));
    }
    draw(hints, screen, carrying ? PLACE_ONE : TAKE_HALF, 3, second + quick_width,
         static_cast<int>(UI_SCREEN_HEIGHT) - static_cast<int>(SECONDARY_BASELINE_FROM_BOTTOM));
}
