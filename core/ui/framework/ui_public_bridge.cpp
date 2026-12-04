#include "ui/framework/ui_types.h"
#include "ui_heap.h"
#include "ui_public_bridge.h"
#include "ui_public_nine_patch.h"
#include "ui_runtime.h"
#include "../inventory/inventory_native.h"
#include "../inventory/inventory_session.h"
#include "../inventory/inventory_input.h"
#include "../inventory/inventory_slots.h"
#include "../inventory/inventory_focus.h"
#include "../components/ui_sprite.h"
#include "state.h"

static void button_info(const void *object, NuMC3DS_UiButtonInfo *output) {
    const UiButtonView *button = static_cast<const UiButtonView *>(object);
    const UiElementView *element = &button->element;
    *output = (NuMC3DS_UiButtonInfo){{element->x, element->y, element->width, element->height},
                                     button->id,
                                     element->active,
                                     element->visible,
                                     element->selected};
}

static void button_state(void *object, int active, int visible) {
    UiElementView *element = static_cast<UiElementView *>(object);
    element->active = active != 0;
    element->visible = visible != 0;
}

static void button_background(void *object, NuMC3DS_UiRect bounds, int pressed) {
    const UiButtonView *button = static_cast<const UiButtonView *>(object);
    if (!button || !button->element.visible) {
        return;
    }
    void *layer = !button->element.active ? button->inactive_background
                  : pressed               ? button->pressed_background
                                          : button->normal_background;
    ui_public_nine_patch_draw(layer, bounds);
}

static void *find_button(void *screen, int id) {
    const UiSharedVector *buttons = &(static_cast<const UiScreenView *>(screen))->buttons;
    for (const UiShared *entry = buttons->begin; entry != buttons->end; entry++) {
        if (entry->object && (static_cast<const UiButtonView *>(entry->object))->id == id) {
            return entry->object;
        }
    }
    return nullptr;
}

static void fill(void *screen, NuMC3DS_UiRect bounds, const float color[4]) {
    const Color value = {color[0], color[1], color[2], color[3]};
    ui_fill(screen, bounds.x, bounds.y, bounds.x + bounds.width, bounds.y + bounds.height, &value);
}

static void draw_stack(void *screen, const void *stack, int x, int y) {
    using DrawItem = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, const void *, int, int, float, float);
    void *renderer = (static_cast<UiContainerInventoryScreenView *>(screen))->item_renderer;
    void *player = (static_cast<UiContainerInventoryScreenView *>(screen))->player;
    (reinterpret_cast<DrawItem>(SEAM_ItemRenderer_renderGuiItem))(renderer, player, stack, x, y, 1.f, 2.f);
    (reinterpret_cast<void (*)(void *, const void *, int, int, int)>(SEAM_InventoryRenderer_renderDurability))(
        renderer, stack, x, y, 0);
    (reinterpret_cast<void (*)(void *, const void *, int, int, u32)>(SEAM_InventoryRenderer_renderCount))(
        renderer, stack, x, y, inventory_stack_count(static_cast<const InventoryStack *>(stack)));
}

static void *create_text(void *screen, const char *text) {
    UiCachedText *cache = static_cast<UiCachedText *>(ui_heap_alloc(sizeof(*cache)));
    if (!cache) {
        return nullptr;
    }
    zero(cache, sizeof(*cache));
    ui_cached_text_set(screen, cache, text);
    return cache;
}

static void set_text(void *screen, void *text, const char *value) {
    ui_cached_text_set(screen, static_cast<UiCachedText *>(text), value);
}

static void draw_text(void *screen, void *text, int x, int y, const float color[4]) {
    const Color value = {color[0], color[1], color[2], color[3]};
    ui_cached_text_draw(screen, static_cast<UiCachedText *>(text), static_cast<float>(x), static_cast<float>(y), 0.f,
                        &value);
}

static void destroy_text(void *text) {
    if (!text) {
        return;
    }
    ui_cached_text_reset(static_cast<UiCachedText *>(text));
    ui_heap_free(text);
}

static void *inventory_screen(const InventoryNative *native) {
    return native->screen;
}

static int inventory_bind_button(void *screen, void *button) {
    const UiSharedVector *buttons = &(static_cast<const UiScreenView *>(screen))->buttons;
    for (const UiShared *entry = buttons->begin; entry != buttons->end; entry++) {
        if (entry->object != button) {
            continue;
        }
        int id = (static_cast<const UiButtonView *>(button))->id;
        UiShared *node =
            (reinterpret_cast<UiShared *(*)(void *, const int *)>(SEAM_BaseSurvivalScreen_container_findOrInsert))(
                static_cast<u8 *>((static_cast<UiContainerInventoryScreenView *>(screen))->navigation_storage), &id);
        if (!node) {
            return 0;
        }
        ui_shared_release(node);
        (reinterpret_cast<void (*)(UiShared *, void *, void *)>(SEAM_Shared_copyFromParts))(node, entry->control,
                                                                                            entry->object);
        return node->object == button;
    }
    return 0;
}

static int button_pressed(void *screen, const void *button) {
    return (static_cast<const UiScreenView *>(screen))->dragging.object == button;
}

static void touch_position(void *screen, int *x, int *y) {
    int raw_x = (reinterpret_cast<int (*)()>(SEAM_TouchPad_getX))();
    int raw_y = (reinterpret_cast<int (*)()>(SEAM_TouchPad_getY))();
    inventory_input_touch(screen, raw_x, raw_y, x, y);
}

static u32 inventory_transfer(const InventoryNative *native, InventorySlot source, InventorySlot destination,
                              u32 count) {
    InventoryModel model;
    inventory_model_init(&model, &inventory_native_access, const_cast<InventoryNative *>(native));
    u32 moved = inventory_model_move(&model, source, destination, count);
    inventory_model_destroy(&model);
    return moved;
}

static void focus_inventory_control(void *screen, UiButtonView *button) {
    UiButtonView *previous = inventory_slots_focused(screen);
    int id;
    if (inventory_session_hover(screen, &id)) {
        previous = inventory_focus_find(screen, id);
    }
    inventory_slots_focus(screen, previous, button);
}

const NuMC3DS_UiFrameworkV1 *ui_public_bridge() {
    static const NuMC3DS_UiFrameworkV1 service = {sizeof(service),
                                                  NUMC3DS_UI_FRAMEWORK_VERSION,
                                                  ui_create_button,
                                                  ui_button_set_label,
                                                  ui_button_set_manual_render,
                                                  ui_button_draw_native,
                                                  button_info,
                                                  button_state,
                                                  find_button,
                                                  fill,
                                                  draw_stack,
                                                  ui_play_button_sound,
                                                  inventory_session_refresh,
                                                  inventory_session_reserve,
                                                  inventory_native_open,
                                                  inventory_native_is_slot,
                                                  inventory_native_enumerate,
                                                  inventory_native_destinations,
                                                  inventory_session_render,
                                                  inventory_screen,
                                                  &inventory_native_access,
                                                  inventory_native_slot,
                                                  inventory_session_hover,
                                                  inventory_native_open_as,
                                                  inventory_bind_button,
                                                  ui_screen_remove_button,
                                                  button_pressed,
                                                  touch_position,
                                                  inventory_session_cancel_gesture,
                                                  inventory_session_context,
                                                  focus_inventory_control,
                                                  inventory_transfer,
                                                  ui_sprite_create_from_location,
                                                  ui_sprite_draw,
                                                  ui_sprite_destroy,
                                                  create_text,
                                                  set_text,
                                                  draw_text,
                                                  destroy_text,
                                                  inventory_session_navigate,
                                                  ui_public_nine_patch_create,
                                                  ui_public_nine_patch_draw,
                                                  release_obj,
                                                  button_background};
    return &service;
}
