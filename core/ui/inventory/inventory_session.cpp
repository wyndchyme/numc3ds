#include <memory>
#include "game_views.h"
#include "ui_heap.h"
#include "chest_layout.h"
#include "inventory_session.h"
#include "inventory_gestures.h"
#include "inventory_native.h"
#include "inventory_pointer.h"
#include "inventory_presentation.h"
#include "inventory_slots.h"
#include "inventory_input.h"
#include "inventory_focus.h"
#include "inventory_navigation.h"
#include "inventory_tabs.h"
#include "inventory_hints.h"
#include "inventory_reopen.h"
#include "inventory_close.h"
#include "hook_manager.h"
#include "ui_runtime.h"
#include "ui_seam_bridge.h"
#include "state.h"
#include "../../../diagnostics/inventory_trace.h"

enum {
    ACTION_PRIMARY,
    ACTION_SECONDARY,
    ACTION_QUICK,
    ACTION_CANCEL,
    ACTION_DROP_ONE,
    ACTION_DROP_ALL,
    ACTION_UP,
    ACTION_DOWN,
    ACTION_LEFT,
    ACTION_RIGHT,
    ACTION_COUNT,
    REPEAT_START_MS = 250,
    REPEAT_INTERVAL_MS = 66,
    DOUBLE_PRESS_MS = 500,
};

static const struct {
    const char *name;
    u32 action;
} bindings[] = {
    {"button.menu_ok", ACTION_PRIMARY},
    {"button.menu_secondary_select", ACTION_SECONDARY},
    {"button.controller_secondary_select", ACTION_SECONDARY},
    {"button.controller_select", ACTION_QUICK},
    {"button.menu_clear", ACTION_QUICK},
    {"button.menu_auto_place", ACTION_QUICK},
    {"button.menu_cancel", ACTION_CANCEL},
    {"button.menu_inventory_cancel", ACTION_CANCEL},
    {"button.menu_inventory_drop", ACTION_DROP_ONE},
    {"button.menu_inventory_drop_all", ACTION_DROP_ALL},
    {"button.menu_up", ACTION_UP},
    {"button.menu_down", ACTION_DOWN},
    {"button.menu_left", ACTION_LEFT},
    {"button.menu_right", ACTION_RIGHT},
};
enum { BINDING_COUNT = sizeof(bindings) / sizeof(bindings[0]) };

struct InventorySession {
    InventorySession *next{};
    ~InventorySession();
    int owns(void *screen);
    UiButtonView *hovered_button();
    void set_hover(UiButtonView *button);
    void center_on(UiButtonView *button);
    bool center_on_tab(int index);
    void place_into(const InventorySlot *slots, u32 count);
    void return_carried();
    void discard_carried();
    void destroy_session();
    void screen_ready(void *screen);
    int ensure_session(void *screen);
    int reserve(void *screen, u32 slots);
    void click_if_changed(int changed);
    void press_slot(int secondary, int touch, u32 trigger);
    int button(void *screen, const UiShared *candidate, int x, int y, int down);
    int action_held(u32 action);
    void move_focus(int direction, UiButtonView *anchor, bool allow_tabs = false);
    void direction_press(int direction);
    void quick_move();
    void drop_at_hover(u32 amount);
    void drop_carried();
    void begin_touch_drop(void *screen, int raw_x, int raw_y);
    int controller(void *client, int binding, int source, int pressed);
    void refresh(void *screen, int pressed_binding);
    void cancel_gesture(void *screen);
    const InventoryNative *context(void *screen);
    void before_pop(void *game, int count);
    int hovered_id(void *screen, int *id);
    void render(void *screen, u32 mask);
    void touch_move(void *screen, int x, int y);
    void on_touch_position(void *screen, int raw_x, int raw_y);
    void on_touch_release(void *screen, int x, int y);
    void on_direction(void *screen, int source, int direction);
    int owns_direction(void *screen, int source);
    void frame(void *screen, u32 mask);
    void on_legacy_selection(void *screen, int direction);
    void on_action_tips(void *screen, int show_quick_move);
    InventoryNative native;
    InventoryModel model;
    InventoryGestures gestures;
    InventoryPointer pointer;
    InventoryPresentation presentation;
    InventoryHints hints;
    InventoryDistributionSlot initial_contributions[INVENTORY_NATIVE_MAX_SLOTS];
    InventorySlot initial_slots[INVENTORY_NATIVE_MAX_SLOTS];
    InventoryDistributionSlot *contributions;
    InventorySlot *slots;
    u32 capacity;
    int binding[BINDING_COUNT];
    int pointer_select;
    int hotbar_left;
    int hotbar_right;
    u32 held;
    int hover;
    int origin;
    int direction;
    int touch;
    int touch_owned;
    bool touch_drop_pending;
    int touch_drop_x;
    int touch_drop_y;
    int gesture_action;
    int flick_origin;
    int focus_id;
    u32 updated_at;
    u32 repeat_at;
    u32 primary_at;
    int primary_slot;
    float primary_x;
    float primary_y;
    int primary_pending;
    int primary_touch;
    int pressed_tab;
    UiButtonView *pressed_control;
};

constinit static InventorySession *sessions{};
constinit static NuMC3DS_Hook touch_release_hook{}, touch_position_hook{}, direction_hook{}, destructor_hook{};
constinit static NuMC3DS_Hook legacy_selection_hook{}, action_tips_hook{};
constinit static NuMC3DS_Hook creative_page_navigation_hook{};
static constexpr float controller_cursor_sensitivity = 1.15f;

static u32 now_ms() {
    return (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
}
static void *method(void *object, u32 offset) {
    return (*static_cast<void ***>(object))[offset / 4];
}
int InventorySession::owns(void *screen) {
    return screen && this->native.screen == screen;
}

static void clear_legacy_selection(void *screen) {
    void *game = (static_cast<UiScreenView *>(screen))->game;
    (reinterpret_cast<void (*)(void *, int)>(SEAM_ClearSelection))(
        (static_cast<MinecraftGameView *>(game))->inventory_selection, -1);
}

UiButtonView *InventorySession::hovered_button() {
    return inventory_focus_at(this->native.screen, this->pointer.x, this->pointer.y);
}

void InventorySession::set_hover(UiButtonView *button) {
    void *screen = this->native.screen;
    UiButtonView *previous = inventory_focus_find(screen, this->focus_id);
    int previous_hover = this->hover;
    this->focus_id = button ? button->id : INVENTORY_NO_SLOT;
    this->hover = button && inventory_native_is_slot(&this->native, button->id) ? button->id : INVENTORY_NO_SLOT;
    if (previous_hover >= 0 && this->hover < 0) {
        InventoryStack empty;
        inventory_stack_init(&empty);
        (reinterpret_cast<void (*)(void *, const void *)>(method(screen, 0x20C)))(screen, &empty);
        inventory_stack_destroy(&empty);
    }
    inventory_slots_focus(screen, previous, button);
    InventorySlot slot = inventory_native_slot(&this->native, this->hover);
    inventory_gestures_move(&this->gestures, this->hover < 0 ? nullptr : &slot);
}

void InventorySession::center_on(UiButtonView *button) {
    if (!button) {
        return;
    }
    inventory_pointer_center(&this->pointer, button->element.x + button->element.width * 0.5f,
                             button->element.y + button->element.height * 0.5f);
    set_hover(button);
}

bool InventorySession::center_on_tab(int index) {
    float x, y;
    if (!inventory_tab_center(this->native.screen, index, x, y)) {
        return false;
    }
    inventory_pointer_center(&this->pointer, x, y);
    set_hover(nullptr);
    return true;
}

void InventorySession::place_into(const InventorySlot *slots, u32 count) {
    for (u32 empty = 0; empty < 2; empty++) {
        for (u32 i = 0; i < count && inventory_stack_count(&this->model.carried); i++) {
            InventoryStack current;
            this->model.access->read(this->model.context, slots[i], &current);
            int vacant = inventory_stack_count(&current) == 0;
            inventory_stack_destroy(&current);
            if (vacant == static_cast<int>(empty)) {
                inventory_model_place(&this->model, slots[i], inventory_stack_count(&this->model.carried));
            }
        }
    }
}

void InventorySession::return_carried() {
    this->touch_drop_pending = false;
    inventory_gestures_cancel(&this->gestures);
    for (int id = INVENTORY_FIRST_PLAYER_SLOT; id <= INVENTORY_LAST_PLAYER_SLOT; id++) {
        this->slots[id - INVENTORY_FIRST_PLAYER_SLOT] = inventory_native_slot(&this->native, id);
    }
    place_into(this->slots, INVENTORY_LAST_PLAYER_SLOT - INVENTORY_FIRST_PLAYER_SLOT + 1);
    inventory_native_drop(&this->native, &this->model, inventory_stack_count(&this->model.carried));
    this->held = 0;
    this->direction = this->touch_owned = 0;
    this->pressed_control = nullptr;
}

/* the server reopened this screen: its slots are authoritative, so the carried stack is discarded, not returned
   or dropped (that would duplicate it) */
void InventorySession::discard_carried() {
    this->touch_drop_pending = false;
    inventory_gestures_cancel(&this->gestures);
    inventory_stack_set_count(&this->model.carried, 0);
    this->held = 0;
    this->direction = this->touch_owned = 0;
    this->primary_pending = 0;
    this->pressed_control = nullptr;
}

void InventorySession::destroy_session() {
    return_carried();
    inventory_model_destroy(&this->model);
    inventory_presentation_destroy(&this->presentation);
    inventory_hints_destroy(&this->hints);
    if (this->slots != this->initial_slots) {
        ui_heap_free(this->slots);
    }
    if (this->contributions != this->initial_contributions) {
        ui_heap_free(this->contributions);
    }
}

void InventorySession::screen_ready(void *screen) {
    InventoryNative candidate = {};
    if (!inventory_native_open(&candidate, screen)) {
        return;
    }
    if (!owns(screen)) {
        inventory_native_open(&this->native, screen);
        this->slots = this->initial_slots;
        this->contributions = this->initial_contributions;
        this->capacity = INVENTORY_NATIVE_MAX_SLOTS;
        inventory_model_init(&this->model, &inventory_native_access, &this->native);
        inventory_gestures_init(&this->gestures, &this->model, this->contributions, INVENTORY_NATIVE_MAX_SLOTS);
        inventory_presentation_init(&this->presentation);
        inventory_hints_init(&this->hints);
        this->origin = INVENTORY_NO_SLOT;
    } else {
        inventory_gestures_cancel(&this->gestures);
    }
    this->hover = INVENTORY_NO_SLOT;
    this->flick_origin = INVENTORY_NO_SLOT;
    this->focus_id = INVENTORY_NO_SLOT;
    this->held = 0;
    this->touch_owned = this->direction = 0;
    this->touch_drop_pending = false;
    this->touch = 1;
    zero(&this->pointer, sizeof(this->pointer));
    inventory_pointer_center(&this->pointer, (static_cast<UiScreenView *>(screen))->width * 0.5f,
                             (static_cast<UiScreenView *>(screen))->height * 0.5f);
    for (u32 i = 0; i < BINDING_COUNT; i++) {
        this->binding[i] = ui_input_binding(screen, bindings[i].name);
    }
    this->pointer_select = ui_input_binding(screen, "button.menu_select");
    this->hotbar_left = ui_input_binding(screen, "button.inventory_left");
    this->hotbar_right = ui_input_binding(screen, "button.inventory_right");
    this->primary_pending = 0;
    this->pressed_tab = -1;
    this->pressed_control = nullptr;
    this->updated_at = now_ms();
    clear_legacy_selection(screen);
    center_on(inventory_slots_focused(screen));
}

int InventorySession::ensure_session(void *screen) {
    if (!owns(screen)) {
        screen_ready(screen);
    }
    return owns(screen);
}

int InventorySession::reserve(void *screen, u32 slots) {
    enum { MAX_SLOTS = 4096u };
    if (slots > MAX_SLOTS || !ensure_session(screen)) {
        return 0;
    }
    if (slots <= this->capacity) {
        return 1;
    }
    InventorySlot *entries = static_cast<InventorySlot *>(ui_heap_alloc(slots * sizeof(*entries)));
    InventoryDistributionSlot *contributions =
        static_cast<InventoryDistributionSlot *>(ui_heap_alloc(slots * sizeof(*contributions)));
    if (!entries || !contributions) {
        if (entries) {
            ui_heap_free(entries);
        }
        if (contributions) {
            ui_heap_free(contributions);
        }
        return 0;
    }
    inventory_gestures_cancel(&this->gestures);
    if (this->slots != this->initial_slots) {
        ui_heap_free(this->slots);
    }
    if (this->contributions != this->initial_contributions) {
        ui_heap_free(this->contributions);
    }
    this->slots = entries;
    this->contributions = contributions;
    this->capacity = slots;
    inventory_gestures_init(&this->gestures, &this->model, contributions, slots);
    return 1;
}

void InventorySession::click_if_changed(int changed) {
    if (changed) {
        ui_seam_play_click_sound((static_cast<UiScreenView *>(this->native.screen))->game);
    }
}

void InventorySession::press_slot(int secondary, int touch, u32 trigger) {
    u32 now = now_ms();
    InventorySlot slot = inventory_native_slot(&this->native, this->hover);
    float dx = this->pointer.x - this->primary_x;
    float dy = this->pointer.y - this->primary_y;
    /* InputComponent 0970C9A0 requires under 500 ms and under 10 UI units
       a double press with nothing to collect is an ordinary press, so a
       quick second press still puts the stack back down */
    int double_press = !secondary && this->primary_pending && this->primary_touch == touch &&
                       this->primary_slot == this->hover && now - this->primary_at < DOUBLE_PRESS_MS &&
                       dx * dx + dy * dy < 100.f;
    inventory_trace_input(INVENTORY_TRACE_PRESS, now - this->primary_at, double_press, this->hover, &this->model,
                          &this->gestures, &this->pointer);
    this->primary_pending = !secondary;
    this->primary_at = now;
    this->primary_slot = this->hover;
    this->primary_x = this->pointer.x;
    this->primary_y = this->pointer.y;
    this->primary_touch = touch;
    this->gesture_action = static_cast<int>(trigger);
    if (double_press && !inventory_slots_is_catalogue(this->native.screen, this->hover) &&
        inventory_stack_count(&this->model.carried)) {
        inventory_gestures_cancel(&this->gestures);
        u32 count = inventory_native_enumerate(&this->native, this->slots);
        u32 collected = inventory_model_coalesce(&this->model, this->slots, count);
        inventory_trace_input(INVENTORY_TRACE_COALESCE, 0, static_cast<int>(collected), this->hover, &this->model,
                              &this->gestures, &this->pointer);
        if (collected) {
            this->primary_pending = 0;
            click_if_changed(1);
            return;
        }
    }
    if (!inventory_stack_count(&this->model.carried) ||
        inventory_slots_is_catalogue(this->native.screen, this->hover)) {
        this->origin = this->hover;
    }
    click_if_changed(inventory_gestures_press(&this->gestures, slot, secondary));
    inventory_trace_input(INVENTORY_TRACE_ACTIVATED, 0, touch, this->hover, &this->model, &this->gestures,
                          &this->pointer);
}

int InventorySession::button(void *screen, const UiShared *candidate, int x, int y, int down) {
    if (!ensure_session(screen)) {
        return 0;
    }
    if (!down) {
        return this->touch_owned;
    }
    this->touch = 1;
    this->direction = 0;
    if (this->touch_owned) {
        return 1;
    }
    UiButtonView *button = inventory_slots_hit(screen, x, y);
    if (inventory_native_is_crafting(&this->native)) {
        this->touch = 1;
        this->direction = 0;
        inventory_pointer_center(&this->pointer, x, y);
        set_hover(button);
        return 0;
    }
    if (button && (!candidate || button != candidate->object)) {
        return 0;
    }
    if (button && !inventory_native_is_slot(&this->native, button->id)) {
        return 0;
    }
    if (!button && !inventory_stack_count(&this->model.carried)) {
        return 0;
    }
    inventory_gestures_cancel(&this->gestures);
    this->touch = this->touch_owned = 1;
    this->held = 0;
    this->direction = 0;
    inventory_pointer_axes(&this->pointer, 0.f, 0.f);
    inventory_pointer_center(&this->pointer, x, y);
    set_hover(button);
    if (this->hover >= 0) {
        press_slot(0, 1, ACTION_PRIMARY);
    } else if (inventory_focus_outside(screen, x, y)) {
        inventory_native_drop(&this->native, &this->model, inventory_stack_count(&this->model.carried));
    }
    return 1;
}

int InventorySession::action_held(u32 action) {
    for (u32 i = 0; i < BINDING_COUNT; i++) {
        if (bindings[i].action == action && (this->held & (1u << i))) {
            return 1;
        }
    }
    return 0;
}

[[gnu::noinline, gnu::noipa]] UiButtonView *inventory_session_navigate(void *, UiButtonView *, int,
                                                                       UiButtonView *next) {
    return next;
}

void InventorySession::move_focus(int direction, UiButtonView *anchor, bool allow_tabs) {
    void *screen = this->native.screen;
    UiButtonView *next = inventory_focus_next(screen, anchor, this->pointer.x, this->pointer.y, direction);
    next = inventory_session_navigate(screen, anchor, direction, next);
    if (next && next != anchor) {
        center_on(next);
    } else if (allow_tabs && direction == 2) {
        center_on_tab(inventory_tab_nearest(screen, this->pointer.x));
    }
}

void InventorySession::direction_press(int direction) {
    void *screen = this->native.screen;
    UiButtonView *anchor = inventory_focus_find(screen, this->focus_id);
    const int tab = inventory_tab_at(screen, this->pointer.x, this->pointer.y);
    if (tab >= 0) {
        if (direction == 1) {
            center_on(inventory_navigation_above_tabs(screen, this->pointer.x, this->pointer.y));
        } else if (direction == 3 || direction == 4) {
            center_on_tab(inventory_tab_neighbor(screen, tab, direction == 3 ? -1 : 1));
        }
        return;
    }
    const auto creative = inventory_navigation_creative(screen, anchor, direction);
    if (creative.handled) {
        if (creative.to_tabs) {
            center_on_tab(inventory_tab_nearest(screen, this->pointer.x));
        } else {
            center_on(creative.button);
        }
        return;
    }
    if (inventory_navigation_page(screen, anchor, direction)) {
        inventory_gestures_cancel(&this->gestures);
        center_on(inventory_slots_focused(screen));
        return;
    }
    move_focus(direction, anchor, true);
}

void InventorySession::quick_move() {
    void *screen = this->native.screen;
    inventory_gestures_cancel(&this->gestures);
    this->primary_pending = 0;
    u32 carried = inventory_stack_count(&this->model.carried);
    if (!carried) {
        (reinterpret_cast<int (*)(void *)>(method(screen, 0x1E0)))(screen);
        clear_legacy_selection(screen);
        return;
    }
    u32 count = inventory_native_destinations(&this->native, this->origin, this->slots);
    place_into(this->slots, count);
    click_if_changed(carried != inventory_stack_count(&this->model.carried));
}

void InventorySession::drop_at_hover(u32 amount) {
    inventory_gestures_cancel(&this->gestures);
    if (!inventory_stack_count(&this->model.carried) && this->hover >= 0) {
        inventory_model_take(&this->model, inventory_native_slot(&this->native, this->hover), amount);
    }
    inventory_native_drop(&this->native, &this->model, amount);
}

void InventorySession::drop_carried() {
    inventory_gestures_cancel(&this->gestures);
    this->primary_pending = 0;
    u32 count = inventory_stack_count(&this->model.carried);
    inventory_native_drop(&this->native, &this->model, count);
    click_if_changed(count != inventory_stack_count(&this->model.carried));
}

void InventorySession::begin_touch_drop(void *screen, int raw_x, int raw_y) {
    if (!ensure_session(screen) || this->touch_owned || inventory_native_is_crafting(&this->native) ||
        !inventory_stack_count(&this->model.carried)) {
        return;
    }
    int x, y;
    inventory_input_touch(screen, raw_x, raw_y, &x, &y);
    if (!inventory_focus_drop_gap(screen, x, y)) {
        return;
    }
    this->touch_drop_pending = true;
    this->touch_drop_x = x;
    this->touch_drop_y = y;
    button(screen, nullptr, x, y, 1);
}

int InventorySession::controller(void *client, int binding, int source, int pressed) {
    void *screen = (reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getScreen))(client);
    if (!ensure_session(screen)) {
        return 0;
    }
    /* the touch mapping emits menu_select before Screen_touchEvent, its coordinates arrive through the button
       handler, which processes the tap */
    if (this->pointer_select >= 0 && binding == this->pointer_select) {
        if (pressed) {
            this->touch = 1;
            this->direction = 0;
        }
        return 1;
    }
    u32 index;
    for (index = 0; index < BINDING_COUNT; index++) {
        if (this->binding[index] >= 0 && this->binding[index] == binding) {
            break;
        }
    }
    if (index == BINDING_COUNT) {
        return 0;
    }
    u32 action = bindings[index].action;
    const bool creative = *static_cast<const u32 *>(screen) == SEAM_ContainerCreativeScreen_vtable;
    if (inventory_native_is_crafting(&this->native) && action < ACTION_UP) {
        return 0;
    }
    int was_held = action_held(action);
    if (!pressed && !was_held) {
        return 0;
    }
    if (pressed && !was_held) {
        if (this->touch_owned) {
            inventory_gestures_cancel(&this->gestures);
            this->touch_owned = 0;
            this->touch_drop_pending = false;
        }
        this->touch = 0;
        UiButtonView *button = hovered_button();
        set_hover(button);
        if (action == ACTION_PRIMARY) {
            this->pressed_tab = inventory_tab_at(screen, this->pointer.x, this->pointer.y);
        }
        if (action == ACTION_PRIMARY && button && !inventory_native_is_slot(&this->native, button->id)) {
            inventory_gestures_cancel(&this->gestures);
            this->pressed_control = button;
        }
    }
    if (pressed) {
        this->held |= 1u << index;
    } else {
        this->held &= ~(1u << index);
    }
    if (was_held == action_held(action)) {
        return 1;
    }
    inventory_trace_input(INVENTORY_TRACE_CONTROLLER, static_cast<u32>(source), binding * 2 + (pressed != 0),
                          this->hover, &this->model, &this->gestures, &this->pointer);
    if (!pressed) {
        if (action == ACTION_PRIMARY && this->pressed_tab >= 0) {
            const int tab = this->pressed_tab;
            this->pressed_tab = -1;
            if (tab == inventory_tab_at(screen, this->pointer.x, this->pointer.y)) {
                return_carried();
                inventory_tab_activate(screen, tab);
            }
            return 1;
        }
        if (action == ACTION_PRIMARY && this->pressed_control) {
            UiButtonView *button = this->pressed_control;
            this->pressed_control = nullptr;
            if (button == hovered_button() && button->owner) {
                return_carried();
                void **listener = *static_cast<void ***>(button->owner);
                (reinterpret_cast<void (*)(void *, void *)>(listener[2]))(button->owner, button);
            }
            return 1;
        }
        if (action <= ACTION_QUICK && this->gesture_action == static_cast<int>(action)) {
            inventory_gestures_cancel(&this->gestures);
        }
        if (action >= ACTION_UP && this->direction == static_cast<int>(action) - ACTION_UP + 1) {
            this->direction = 0;
            for (u32 held = ACTION_UP; held < ACTION_COUNT; held++) {
                if (action_held(held)) {
                    this->direction = static_cast<int>(held) - ACTION_UP + 1;
                    this->repeat_at = now_ms() + REPEAT_INTERVAL_MS;
                    break;
                }
            }
        }
        return 1;
    }
    if (action >= ACTION_UP) {
        this->direction = static_cast<int>(action) - ACTION_UP + 1;
        this->repeat_at = now_ms() + REPEAT_START_MS;
        direction_press(this->direction);
    } else if (action == ACTION_CANCEL) {
        return_carried();
        (reinterpret_cast<void (*)(void *)>(method(screen, 0x1BC)))(screen);
    } else if (action == ACTION_DROP_ONE || action == ACTION_DROP_ALL) {
        drop_at_hover(action == ACTION_DROP_ONE ? 1 : 255);
    } else if (creative && action == ACTION_SECONDARY) {
        inventory_gestures_cancel(&this->gestures);
        this->primary_pending = 0;
        inventory_native_clear_hotbar(&this->native);
        click_if_changed(1);
    } else if (this->hover < 0) {
        if (action == ACTION_PRIMARY && inventory_focus_drop_gap(screen, this->pointer.x, this->pointer.y)) {
            drop_carried();
        } else if (action <= ACTION_QUICK && inventory_focus_outside(screen, this->pointer.x, this->pointer.y)) {
            inventory_native_drop(&this->native, &this->model, action == ACTION_SECONDARY ? 1 : 255);
        }
    } else if (action == ACTION_QUICK && !creative) {
        quick_move();
    } else {
        const bool take_one = creative && action == ACTION_PRIMARY &&
                              inventory_slots_is_catalogue(screen, this->hover);
        press_slot(take_one || action == ACTION_SECONDARY, 0, action);
    }
    return 1;
}

void InventorySession::refresh(void *screen, int pressed_binding) {
    if (pressed_binding >= 0 && (pressed_binding == this->hotbar_left || pressed_binding == this->hotbar_right)) {
        if (UiButtonView *button = inventory_slots_focused(screen); button && button->id != this->focus_id) {
            inventory_gestures_cancel(&this->gestures);
            this->primary_pending = 0;
            this->touch = 0;
            center_on(button);
            return;
        }
    }
    if (owns(screen) && !this->touch) {
        set_hover(hovered_button());
    }
}

void InventorySession::cancel_gesture(void *screen) {
    if (!owns(screen)) {
        return;
    }
    inventory_gestures_cancel(&this->gestures);
    this->touch_drop_pending = false;
}

const InventoryNative *InventorySession::context(void *screen) {
    return owns(screen) ? &this->native : nullptr;
}

void InventorySession::before_pop(void *game, int count) {
    if (count <= 0 || !this->native.screen || (static_cast<UiScreenView *>(this->native.screen))->game != game) {
        return;
    }
    void *client = ui_screen_client(this->native.screen);
    if (count > 1 ||
        (reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getScreen))(client) == this->native.screen) {
        return_carried();
    }
}

int InventorySession::hovered_id(void *screen, int *id) {
    if (!owns(screen)) {
        return 0;
    }
    *id = inventory_native_is_crafting(&this->native) ? this->focus_id : this->hover;
    return 1;
}

void InventorySession::render(void *screen, u32 mask) {
    float x = this->pointer.x;
    float y = this->pointer.y;
    u32 target = UI_SCREEN_BOTTOM;
    if (y < 0.f && chest_layout_active(screen)) {
        /* the cursor is over the chest on the top screen */
        target = UI_SCREEN_TOP;
        x += CHEST_LAYOUT_TOP_OFFSET_X;
        y += CHEST_LAYOUT_TOP_OFFSET_Y;
    }
    if (!(mask & target) || !ensure_session(screen)) {
        return;
    }
    inventory_presentation_draw(&this->presentation, screen, &this->model.carried, x, y, !this->touch);
}

void InventorySession::touch_move(void *screen, int x, int y) {
    if (owns(screen) && this->touch_owned) {
        if (this->touch_drop_pending) {
            const float dx = static_cast<float>(x) - this->touch_drop_x;
            const float dy = static_cast<float>(y) - this->touch_drop_y;
            if (dx * dx + dy * dy >= 100.f || !inventory_focus_drop_gap(screen, x, y)) {
                this->touch_drop_pending = false;
            }
        }
        inventory_pointer_center(&this->pointer, x, y);
        set_hover(inventory_slots_hit(screen, x, y));
        return;
    }
}

void InventorySession::on_touch_position(void *screen, int raw_x, int raw_y) {
    if (!owns(screen) || !this->touch_owned) {
        return;
    }
    int x, y;
    inventory_input_touch(screen, raw_x, raw_y, &x, &y);
    touch_move(screen, x, y);
}

void InventorySession::on_touch_release(void *screen, int x, int y) {
    if (owns(screen) && this->touch_owned) {
        touch_move(screen, x, y);
        inventory_gestures_cancel(&this->gestures);
        if (this->touch_drop_pending) {
            this->touch_drop_pending = false;
            drop_carried();
        }
        inventory_trace_input(INVENTORY_TRACE_RELEASE, now_ms() - this->primary_at, 0, this->hover, &this->model,
                              &this->gestures, &this->pointer);
        this->touch_owned = 0;
        set_hover(nullptr);
        return;
    }
    (reinterpret_cast<void (*)(void *, int, int)>(touch_release_hook.trampoline))(screen, x, y);
}

void InventorySession::on_direction(void *screen, int source, int direction) {
    if (owns_direction(screen, source)) {
        return;
    }
    (reinterpret_cast<void (*)(void *, int, int)>(direction_hook.trampoline))(screen, source, direction);
}

int InventorySession::owns_direction(void *screen, int source) {
    return source == 1 && ensure_session(screen);
}

void InventorySession::frame(void *screen, u32 mask) {
    if (!(mask & UI_SCREEN_BOTTOM) || !ensure_session(screen)) {
        return;
    }
    u32 now = now_ms();
    u32 elapsed = now - this->updated_at;
    this->updated_at = now;
    if (!this->touch_owned) {
        float x, y;
        inventory_input_axes(&x, &y);
        if (x != 0.f || y != 0.f) {
            this->touch = 0;
            if (!this->pointer.moving) {
                this->flick_origin = this->focus_id;
            }
        }
        inventory_pointer_axes(&this->pointer, x, y);
    }
    if (!this->touch) {
        float old_x = this->pointer.x;
        float old_y = this->pointer.y;
        int was_moving = this->pointer.moving;
        float left, top, right, bottom;
        chest_layout_bounds(screen, &left, &top, &right, &bottom);
        int direction = inventory_pointer_step_in(&this->pointer, elapsed * 0.001f, controller_cursor_sensitivity,
                                                  left, top, right, bottom);
        if (was_moving && !this->pointer.moving) {
            UiButtonView *anchor = inventory_focus_find(screen, this->flick_origin);
            UiButtonView *current = hovered_button();
            if (direction && anchor && (!current || current == anchor)) {
                move_focus(direction, anchor);
            } else if (current && current != anchor) {
                center_on(current);
            }
        }
        if (direction || old_x != this->pointer.x || old_y != this->pointer.y) {
            set_hover(hovered_button());
        }
    }
    if (this->direction && static_cast<s32>(now - this->repeat_at) >= 0) {
        direction_press(this->direction);
        this->repeat_at = now + REPEAT_INTERVAL_MS;
    }
}

InventorySession::~InventorySession() {
    destroy_session();
}

static InventorySession *session_for(void *screen, bool create = false) {
    for (InventorySession *context = sessions; context; context = context->next) {
        if (context->native.screen == screen && screen) {
            return context;
        }
    }
    InventoryNative candidate{};
    if (!create || !inventory_native_open(&candidate, screen)) {
        return nullptr;
    }
    auto *context = static_cast<InventorySession *>(ui_heap_alloc(sizeof(InventorySession)));
    if (!context) {
        return nullptr;
    }
    std::construct_at(context);
    context->screen_ready(screen);
    context->next = sessions;
    sessions = context;
    return context;
}

void inventory_session_screen_ready(void *screen) {
    if (InventorySession *context = session_for(screen)) {
        context->screen_ready(screen);
    } else {
        session_for(screen, true);
    }
}

void inventory_session_touch_begin(void *screen, int raw_x, int raw_y) {
    if (InventorySession *context = session_for(screen, true)) {
        context->begin_touch_drop(screen, raw_x, raw_y);
    }
}

int inventory_session_reserve(void *screen, u32 slots) {
    InventorySession *context = session_for(screen, true);
    return context ? context->reserve(screen, slots) : 0;
}

int inventory_session_button(void *screen, const UiShared *candidate, int x, int y, int down) {
    InventorySession *context = session_for(screen, true);
    return context ? context->button(screen, candidate, x, y, down) : 0;
}

int inventory_session_controller(void *client, int binding, int source, int pressed) {
    void *screen = reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getScreen)(client);
    InventorySession *context = session_for(screen, true);
    return context ? context->controller(client, binding, source, pressed) : 0;
}

void inventory_session_refresh(void *screen, int pressed_binding) {
    InventorySession *context = session_for(screen, false);
    if (context) {
        context->refresh(screen, pressed_binding);
    }
}

void inventory_session_refresh(void *screen) {
    inventory_session_refresh(screen, -1);
}

void inventory_session_cancel_gesture(void *screen) {
    InventorySession *context = session_for(screen, false);
    if (context) {
        context->cancel_gesture(screen);
    }
}

const InventoryNative *inventory_session_context(void *screen) {
    InventorySession *context = session_for(screen, false);
    return context ? context->context(screen) : nullptr;
}

int inventory_session_hover(void *screen, int *id) {
    InventorySession *context = session_for(screen, false);
    return context ? context->hovered_id(screen, id) : 0;
}

int inventory_session_pointer(void *screen, float *x, float *y, int *carrying) {
    InventorySession *context = session_for(screen, false);
    int unused;
    if (!context || !context->hovered_id(screen, &unused)) {
        return 0;
    }
    *x = context->pointer.x;
    *y = context->pointer.y;
    *carrying = inventory_stack_count(&context->model.carried) != 0;
    return 1;
}

void inventory_session_render(void *screen, u32 mask) {
    InventorySession *context = session_for(screen, true);
    if (context) {
        context->render(screen, mask);
    }
}

int inventory_session_owns_direction(void *screen, int source) {
    InventorySession *context = session_for(screen, true);
    return context ? context->owns_direction(screen, source) : 0;
}

void inventory_session_frame(void *screen, u32 mask) {
    InventorySession *context = session_for(screen, true);
    if (context) {
        context->frame(screen, mask);
    }
}

void inventory_session_before_pop(void *game, int count) {
    for (InventorySession *context = sessions; context; context = context->next) {
        context->before_pop(game, count);
    }
}

int inventory_session_discard_carried(void *screen) {
    InventorySession *context = session_for(screen, false);
    if (!context) {
        return 0;
    }
    context->discard_carried();
    return 1;
}

static void on_touch_position(void *screen, int raw_x, int raw_y) {
    reinterpret_cast<void (*)(void *, int, int)>(touch_position_hook.trampoline)(screen, raw_x, raw_y);
    if (InventorySession *context = session_for(screen)) {
        context->on_touch_position(screen, raw_x, raw_y);
    }
}

static void on_touch_release(void *screen, int x, int y) {
    if (InventorySession *context = session_for(screen)) {
        context->on_touch_release(screen, x, y);
    } else {
        reinterpret_cast<void (*)(void *, int, int)>(touch_release_hook.trampoline)(screen, x, y);
    }
}

static void on_direction(void *screen, int source, int direction) {
    if (InventorySession *context = session_for(screen)) {
        context->on_direction(screen, source, direction);
    } else {
        reinterpret_cast<void (*)(void *, int, int)>(direction_hook.trampoline)(screen, source, direction);
    }
}

static void on_legacy_selection(void *screen, int direction) {
    if (inventory_slots_apply_requested_focus(screen)) {
        return;
    }
    if (InventorySession *context = session_for(screen)) {
        context->on_legacy_selection(screen, direction);
    } else {
        reinterpret_cast<void (*)(void *, int)>(legacy_selection_hook.trampoline)(screen, direction);
    }
}

static void on_action_tips(void *screen, int show_quick_move) {
    if (InventorySession *context = session_for(screen)) {
        context->on_action_tips(screen, show_quick_move);
    } else {
        reinterpret_cast<void (*)(void *, int)>(action_tips_hook.trampoline)(screen, show_quick_move);
    }
}

static int on_creative_page_navigation(void *screen, int binding) {
    // the container stores its registered menu-up and menu-down bindings here
    const auto *bindings = reinterpret_cast<const s16 *>(static_cast<const u8 *>(screen) + 0x174);
    for (int index = 0; index < 2; index++) {
        if (bindings[index] >= 0 && bindings[index] == binding) {
            if (InventorySession *context = session_for(screen, true)) {
                context->touch = 0;
                context->direction_press(index + 1);
                return 1;
            }
        }
    }
    return reinterpret_cast<int (*)(void *, int)>(creative_page_navigation_hook.trampoline)(screen, binding);
}

static void on_destructor(void *screen) {
    InventorySession **link = &sessions;
    while (*link && (*link)->native.screen != screen) {
        link = &(*link)->next;
    }
    if (InventorySession *context = *link) {
        *link = context->next;
        std::destroy_at(context);
        ui_heap_free(context);
    }
    (reinterpret_cast<void (*)(void *)>(destructor_hook.trampoline))(screen);
}

void InventorySession::on_legacy_selection(void *screen, int direction) {
    if (owns(screen)) {
        return;
    }
    (reinterpret_cast<void (*)(void *, int)>(legacy_selection_hook.trampoline))(screen, direction);
}

void InventorySession::on_action_tips(void *screen, int show_quick_move) {
    if (!owns(screen) || inventory_native_is_crafting(&this->native)) {
        (reinterpret_cast<void (*)(void *, int)>(action_tips_hook.trampoline))(screen, show_quick_move);
        return;
    }
    int carrying = inventory_stack_count(&this->model.carried) != 0;
    int can_quick_move = carrying;
    if (!can_quick_move && this->hover >= 0) {
        InventoryStack item;
        this->model.access->read(this->model.context, inventory_native_slot(&this->native, this->hover), &item);
        can_quick_move = inventory_stack_count(&item) != 0;
        inventory_stack_destroy(&item);
    }
    bool clear_hotbar = inventory_native_can_clear_hotbar(&this->native, this->hover);
    bool drop_target = carrying && this->hover < 0 &&
                       inventory_focus_drop_gap(screen, this->pointer.x, this->pointer.y);
    inventory_hints_draw(&this->hints, screen, carrying, show_quick_move && can_quick_move, clear_hotbar, drop_target);
}

int inventory_session_install() {
    int result = inventory_native_install();
    if (result) {
        return result;
    }
    result = inventory_reopen_install();
    if (result) {
        return result;
    }
    result = inventory_close_install();
    if (result) {
        return result;
    }
    result = inventory_navigation_install();
    if (result) {
        return result;
    }
    result = chest_layout_install();
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&creative_page_navigation_hook, SEAM_CreativeInventory_pageNavigationButton,
                                     on_creative_page_navigation, 0xE92D4010u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&legacy_selection_hook, SEAM_ContainerScreen_moveSelection, on_legacy_selection,
                               0xED9F0A2Eu, 0xE92D4070u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&action_tips_hook, SEAM_ContainerController_renderInventoryActionTips, on_action_tips,
                               0xE92D4FF3u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&touch_release_hook, SEAM_Screen_onTouchRelease, on_touch_release, 0xE92D4FF0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&touch_position_hook, SEAM_Screen_setTouchPosition, on_touch_position, 0xE92D4010u,
                               0xE1A04002u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&direction_hook, SEAM_ContainerScreen_onDirectionPressed, on_direction, 0xE5903000u,
                               0xE5933190u);
    if (result) {
        return result;
    }
    return hook_install_pair(&destructor_hook, SEAM_BaseSurvivalScreen_dtor, on_destructor, 0xE59F22C8u, 0xE92D43F0u);
}
