#include "game_views.h"
#include "inventory_slot_feedback.h"
#include "hook_manager.h"
#include "ui_types.h"
#include "../inventory/inventory_session.h"
#include "../inventory/inventory_focus.h"
#include "../inventory/inventory_slots.h"
#include "../inventory/inventory_native.h"
#include "../../../diagnostics/inventory_render_timing.h"
#include "../framework/ui_runtime.h"

enum {
    INVENTORY_FOCUSED_SLOT = 0x110,
    INVENTORY_PALETTE_OUTLINE = 0x94,
    INVENTORY_GRID_OUTLINE = 0x98,
};

enum {
    SLOT_FEEDBACK_LAYERS = 2,
    SLOT_INTERIOR_SIZE = 31,
    GRID_OUTLINE_INSET = 3,
    PALETTE_OUTLINE_INSET = 2,
    EQUIPMENT_OUTLINE_X_INSET = 2,
    EQUIPMENT_FIRST_SLOT = 100,
    EQUIPMENT_LAST_SLOT = 104,
};

struct SlotFeedback {
    const UiNinePatchLayerView *layer;
    float inset_x, inset_y;
    float left, top, right, bottom;
    int visible;
};

struct FeedbackPass {
    SlotFeedback slots[SLOT_FEEDBACK_LAYERS];
    void *screen;
};

struct HudSlotRendererView {
    u8 prefix[0x0C];
    void *game;
};
static_assert(offsetof(HudSlotRendererView, game) == 0x0C);

constinit static NuMC3DS_Hook nine_patch_draw{};
constinit static NuMC3DS_Hook hud_slot_render{};
constinit static FeedbackPass *current_pass{};
constinit static bool show_selected_hotbar_frame{};
static constexpr Color java_slot_tint = {1.f, 1.f, 1.f, 128.f / 255.f};

using NinePatchDrawFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, float, float);
using FillRectFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, const Color *, float, float, float, float);
using HudSlotRenderFn =
    void(__attribute__((pcs("aapcs-vfp"))) *)(HudSlotRendererView *, int, int, int, int, float);

[[gnu::pcs("aapcs-vfp")]] static void render_hud_slot(HudSlotRendererView *renderer, int slot, int x, int y,
                                                     int draw_frames, float partial_tick) {
    bool gameplay = false;
    if (draw_frames) {
        void *screen = current_pass
                           ? current_pass->screen
                           : reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getScreen)(renderer->game);
        const u32 vtable = screen ? *static_cast<const u32 *>(screen) : 0u;
        gameplay = vtable == SEAM_InGamePlayScreen_vtable;
        draw_frames = gameplay || vtable == SEAM_ContainerInventoryScreen_vtable ||
                      vtable == SEAM_ContainerCreativeScreen_vtable;
    }
    const bool previous = show_selected_hotbar_frame;
    show_selected_hotbar_frame = gameplay;
    (reinterpret_cast<HudSlotRenderFn>(hud_slot_render.trampoline))(renderer, slot, x, y, draw_frames, partial_tick);
    show_selected_hotbar_frame = previous;
}

[[gnu::pcs("aapcs-vfp")]] static void draw_selected_hotbar_frame(void *layer, void *tessellator, float x, float y) {
    if (show_selected_hotbar_frame) {
        reinterpret_cast<NinePatchDrawFn>(SEAM_NinePatchLayer_draw)(layer, tessellator, x, y);
    }
}

[[gnu::pcs("aapcs-vfp")]] static void draw_nine_patch(void *layer, void *tessellator, float x, float y) {
    if (current_pass) {
        for (unsigned i = 0; i < SLOT_FEEDBACK_LAYERS; i++) {
            SlotFeedback *slot = &current_pass->slots[i];
            if (layer != slot->layer) {
                continue;
            }
            slot->left = x + slot->inset_x;
            slot->top = y + slot->inset_y;
            slot->right = slot->left + static_cast<int>(SLOT_INTERIOR_SIZE);
            slot->bottom = slot->top + static_cast<int>(SLOT_INTERIOR_SIZE);
            slot->visible = 1;
            return;
        }
    }
    (reinterpret_cast<NinePatchDrawFn>(nine_patch_draw.trampoline))(layer, tessellator, x, y);
}

static float grid_outline_x_inset(void *screen) {
    InventoryNative native = {};
    if (inventory_native_open(&native, screen) && inventory_native_is_slot(&native, EQUIPMENT_FIRST_SLOT)) {
        const u8 *game = static_cast<const u8 *>(ui_screen_game(screen));
        const u8 *inventory_state =
            static_cast<const u8 *>((reinterpret_cast<const MinecraftGameView *>(game))->inventory_selection);
        int focused_slot = *reinterpret_cast<const int *>(inventory_state + INVENTORY_FOCUSED_SLOT);
        if (focused_slot >= EQUIPMENT_FIRST_SLOT && focused_slot <= EQUIPMENT_LAST_SLOT) {
            return EQUIPMENT_OUTLINE_X_INSET;
        }
    }
    return GRID_OUTLINE_INSET;
}

void inventory_slot_feedback_render(InventoryScreenRenderFn render, void *screen, void *x, void *y, unsigned mask,
                                    float partial_tick) {
    u32 timing = inventory_render_timing_begin();
    inventory_session_frame(screen, mask);
    FeedbackPass pass = {};
    pass.screen = screen;
    FeedbackPass *previous = current_pass;
    /* the embedded inventory renderer draws the palette and ordinary slot outlines, other nine-patches, including
       tabs and buttons, stay native */
    pass.slots[0].layer =
        *reinterpret_cast<const UiNinePatchLayerView **>(static_cast<u8 *>(screen) + INVENTORY_PALETTE_OUTLINE);
    pass.slots[1].layer =
        *reinterpret_cast<const UiNinePatchLayerView **>(static_cast<u8 *>(screen) + INVENTORY_GRID_OUTLINE);
    /* native slot backgrounds are 33 pixels with a one-pixel bevel, grid outlines start two pixels before the
       background. palette outlines start one pixel before it, Equipment uses the grid Y and palette X inset */
    pass.slots[0].inset_x = pass.slots[0].inset_y = PALETTE_OUTLINE_INSET;
    pass.slots[1].inset_x = grid_outline_x_inset(screen);
    pass.slots[1].inset_y = GRID_OUTLINE_INSET;
    current_pass = &pass;
    u32 native_started = inventory_render_timing_mark(timing);
    render(screen, x, y, mask, partial_tick);
    inventory_render_timing_native_done(native_started);
    current_pass = previous;
    int hover = -1;
    int owned = inventory_session_hover(screen, &hover);
    unsigned hovered_layer = inventory_slots_is_catalogue(screen, hover) ? 0u : 1u;
    const UiButtonView *hovered_button =
        owned && hover >= 0 && pass.slots[hovered_layer].visible ? inventory_focus_find(screen, hover) : nullptr;

    /* native item passes can draw the same outline twice, Blend once after
       their item/count draws, matching Java's foreground hover tint */
    for (unsigned i = 0; i < SLOT_FEEDBACK_LAYERS; i++) {
        const SlotFeedback *slot = &pass.slots[i];
        if (!slot->visible) {
            continue;
        }
        bool show = !owned;
        if (hovered_button && i == hovered_layer) {
            const UiElementView &bounds = hovered_button->element;
            float center_x = bounds.x + bounds.width * 0.5f;
            float center_y = bounds.y + bounds.height * 0.5f;
            show = center_x >= slot->left && center_x < slot->right && center_y >= slot->top && center_y < slot->bottom;
        }
        if (show) {
            (reinterpret_cast<FillRectFn>(SEAM_GuiComponent_fillFloats))(screen, &java_slot_tint, slot->left, slot->top,
                                                                         slot->right, slot->bottom);
        }
    }
    inventory_session_render(screen, mask);
    inventory_render_timing_end(timing, mask);
}

int inventory_slot_feedback_install() {
    int result = hook_install_pair(&nine_patch_draw, SEAM_NinePatchLayer_draw, draw_nine_patch, 0xE92D41F0u, 0xE1A08001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&hud_slot_render, SEAM_InventorySlotRenderer_renderHudSlot, render_hud_slot, 0xE92D4FF0u,
                               0xE1A06000u);
    return result ? result : hook_manager_patch_call(SEAM_InventorySlotRenderer_drawSelectedFrameCall, 0xEB0247E8u,
                                                    reinterpret_cast<u32>(draw_selected_hotbar_frame));
}
