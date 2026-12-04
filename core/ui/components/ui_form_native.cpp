#include <memory>
#include "ui_heap.h"
#include "../screens/chat/chat_ui.h"
#include "ui_form_internal.h"
#include "ui_control_metrics.h"
#include "ui_native_clip.h"

UiForm *ui_form_for_screen(void *screen) {
    for (UiForm *form = g_form_registry; form; form = form->registry_next) {
        if (form->screen == screen && screen) {
            return form;
        }
    }
    if (g_constructing_form && !g_constructing_form->screen && screen) {
        g_constructing_form->screen = screen;
        return g_constructing_form;
    }
    return nullptr;
}

int ui_form_enter(UiForm *form) {
    if (!form || form->destroy_pending) {
        return 0;
    }
    form->dispatch_depth++;
    return 1;
}

void ui_form_leave(UiForm *form) {
    if (!form || !form->dispatch_depth) {
        return;
    }
    form->dispatch_depth--;
    if (form->dispatch_depth) {
        return;
    }
    if (form->destroy_pending && !form->is_open) {
        ui_form_destroy(form);
        return;
    }
    if ((form->destroy_pending || form->status != UI_FORM_OK) && form->is_open && !form->is_closing) {
        ui_form_close(form);
    }
    /* native widgets may still be returning from their ButtonOwner callback, replaced controls and rebuilds are
       committed at the next render boundary */
}

void ui_form_release_widgets(UiForm *form) {
    for (unsigned index = 0; index < form->field_count; index++) {
        const UiFormWidgetOps *operations = ui_form_widget_ops(form->fields[index].kind);
        if (operations) {
            operations->destroy(form, &form->fields[index]);
        }
    }
    for (unsigned index = 0; index < form->tab_count; index++) {
        ui_screen_remove_button(form->screen, form->tabs[index].button_obj);
        form->tabs[index].button_obj = nullptr;
    }
    ui_screen_remove_button(form->screen, form->left_action.button_obj);
    ui_screen_remove_button(form->screen, form->right_action.button_obj);
    form->left_action.button_obj = nullptr;
    form->right_action.button_obj = nullptr;
    ui_spatial_clear(&form->spatial);
    if (form->screen) {
        ui_screen_clear_selection(form->screen);
    }
    form->active_dropdown_id = 0;
}

void form_setup(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (!form || form->status != UI_FORM_OK || form->row_open) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return;
    }
    int focus = form->focus_id[form->current_tab];
    ui_form_release_widgets(form);
    if (!ui_form_prepare_layout(form)) {
        return;
    }
    form->input_bindings = ui_resolve_input_bindings(screen);
    form->shortcut_binding = form->shortcut ? ui_input_binding(screen, form->shortcut_binding_name) : -1;
    for (unsigned index = 0; index < form->tab_count; index++) {
        UiRect row = {form->style.margin, 26, 320 - 2 * form->style.margin, 20};
        UiRect bounds = ui_layout_column(row, index, form->tab_count, 3);
        UiFormTab *tab = &form->tabs[index];
        tab->x = bounds.x;
        tab->y = bounds.y;
        tab->width = bounds.width;
        tab->height = bounds.height;
        tab->button_obj = ui_create_button(screen, tab->id, bounds.x, bounds.y, bounds.width, bounds.height, tab->label,
                                           1, UI_SCREEN_BOTTOM);
        if (!tab->button_obj) {
            ui_form_fail(form, UI_FORM_WIDGET_ERROR);
            break;
        }
        ui_button_set_latched(tab->button_obj, static_cast<int>(index) == form->current_tab);
        ui_screen_add_selectable(screen, tab->button_obj);
        ui_spatial_add(&form->spatial, tab->id, tab->x, tab->y, tab->width, tab->height, tab->button_obj);
    }
    for (unsigned index = 0; index < form->field_count && form->status == UI_FORM_OK; index++) {
        UiFormField *field = &form->fields[index];
        const UiFormWidgetOps *operations = ui_form_widget_ops(field->kind);
        if (!operations || !operations->create(form, field)) {
            ui_form_fail(form, UI_FORM_WIDGET_ERROR);
            break;
        }
        ui_form_native_move_widget(form, field);
        if (operations->interactive) {
            if (ui_spatial_add(&form->spatial, field->id, field->logical.x, form->viewport.y + field->logical.y,
                               field->width, field->height, field->button_obj) < 0) {
                ui_form_fail(form, UI_FORM_CAPACITY_ERROR);
                break;
            }
            ui_spatial_set_active(&form->spatial, field->id,
                                  ui_form_widget_interactive(field) && field->tab_index == form->current_tab);
        }
    }
    for (unsigned index = 0; index < 2 && form->status == UI_FORM_OK; index++) {
        UiFormAction *action = index ? &form->right_action : &form->left_action;
        int id = index ? UI_FORM_ACTION_RIGHT_ID : UI_FORM_ACTION_LEFT_ID;
        int margin = form->style.footer_margin ? form->style.footer_margin : form->style.margin;
        UiRect row = {margin, form->style.footer_y, 320 - 2 * margin, form->style.footer_height};
        int both_actions = form->left_action.label[0] && form->right_action.label[0];
        UiRect bounds = both_actions ? ui_layout_column(row, index, 2, form->style.column_spacing) : row;
        if (!action->label[0]) {
            continue;
        }
        action->button_obj = ui_create_button(screen, id, bounds.x, bounds.y, bounds.width, bounds.height,
                                              action->label, 1, UI_SCREEN_BOTTOM);
        if (!action->button_obj) {
            ui_form_fail(form, UI_FORM_WIDGET_ERROR);
            break;
        }
        ui_screen_add_selectable(screen, action->button_obj);
        ui_spatial_add(&form->spatial, id, bounds.x, bounds.y, bounds.width, bounds.height, action->button_obj);
        ui_form_set_action_enabled(form, index, !action->disabled);
    }
    if (form->status != UI_FORM_OK) {
        ui_form_release_widgets(form);
        return;
    }
    if (form->left_action.label[0] && form->right_action.label[0]) {
        ui_spatial_set_links(&form->spatial, UI_FORM_ACTION_LEFT_ID, -1, -1, -1, UI_FORM_ACTION_RIGHT_ID);
        ui_spatial_set_links(&form->spatial, UI_FORM_ACTION_RIGHT_ID, -1, -1, UI_FORM_ACTION_LEFT_ID, -1);
    }
    for (unsigned index = 0; index < form->field_count; index++) {
        UiFormField *field = &form->fields[index];
        ui_spatial_set_links(&form->spatial, field->id, field->nav_up, field->nav_down, field->nav_left,
                             field->nav_right);
    }
    if (!focus || !ui_spatial_select_id(&form->spatial, focus)) {
        focus = 0;
        for (unsigned index = 0; index < form->field_count; index++) {
            if (ui_form_widget_interactive(&form->fields[index]) &&
                form->fields[index].tab_index == form->current_tab) {
                focus = form->fields[index].id;
                break;
            }
        }
        if (focus) {
            ui_spatial_select_id(&form->spatial, focus);
        } else {
            for (unsigned index = 0; index < form->spatial.count; index++) {
                if (ui_spatial_select_index(&form->spatial, static_cast<int>(index))) {
                    break;
                }
            }
        }
    }
    ui_form_reveal_focus(form);
    form_sync_screen_selection(form);
}

void ui_form_native_move_widget(UiForm *form, UiFormField *field) {
    int visible = field->visible && field->tab_index == form->current_tab;
    if (field->button_obj) {
        UiElementView *element = static_cast<UiElementView *>(field->button_obj);
        element->x = field->x;
        element->y = field->y;
        int size_changed = element->width != field->width || element->height != field->height;
        element->width = field->width;
        element->height = field->height;
        element->visible = static_cast<u8>(visible);
        int intersects =
            field->y < form->viewport.y + form->viewport.height && field->y + field->height > form->viewport.y;
        element->active = static_cast<u8>(visible && field->enabled && intersects);
        if (field->kind == UI_FORM_FIELD_SWITCH && !field->has_fixed_layout) {
            element->x = field->row_columns > 1 ? field->x : field->x + field->width - 45;
            element->y += (field->height - UI_TOGGLE_HEIGHT) / 2;
            element->width = UI_TOGGLE_WIDTH;
            element->height = UI_TOGGLE_HEIGHT;
        }
        if (field->kind != UI_FORM_FIELD_SLIDER && field->kind != UI_FORM_FIELD_SWITCH &&
            field->kind != UI_FORM_FIELD_CHECKBOX) {
            UiButtonView *button = static_cast<UiButtonView *>(field->button_obj);
            if (size_changed) {
                ui_seam_nine_patch_set_size(button->normal_background, field->width, field->height);
                ui_seam_nine_patch_set_size(button->pressed_background, field->width, field->height);
                ui_seam_nine_patch_set_size(button->inactive_background, field->width, field->height);
            }
            button->normal_label = field->has_custom_color ? field->text_color : form->style.button_text;
            button->pressed_label = field->has_custom_color ? field->text_color : form->style.pressed_text;
            button->inactive_label = form->style.inactive_text;
        }
    }
}

void ui_form_sync_tab(UiForm *form) {
    if (!ui_form_prepare_layout(form)) {
        return;
    }
    ui_form_apply_scroll(form);
    for (unsigned index = 0; index < form->tab_count; index++) {
        ui_button_set_latched(form->tabs[index].button_obj, static_cast<int>(index) == form->current_tab);
    }
    int focus = form->focus_id[form->current_tab];
    if (!focus || !ui_spatial_select_id(&form->spatial, focus)) {
        for (unsigned index = 0; index < form->field_count; index++) {
            UiFormField *field = &form->fields[index];
            if (field->tab_index == form->current_tab && ui_form_widget_interactive(field)) {
                ui_spatial_select_id(&form->spatial, field->id);
                break;
            }
        }
    }
    form->touch_slider_id = 0;
    form->touch_scrolling = 0;
    form->touch_in_content = 0;
    ui_form_reveal_focus(form);
    form_sync_screen_selection(form);
}

void form_closed(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (form) {
        form->is_open = 0;
        form->is_closing = 1;
        ui_form_destroy(form);
    }
}

static void leased_setup(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (ui_form_enter(form)) {
        form_setup(screen);
        ui_form_leave(form);
    }
}

static void leased_render(void *screen, int x, int y, int mask, float tick) {
    UiForm *form = ui_form_for_screen(screen);
    if (form && !form->dispatch_depth && !form->is_closing) {
        if (form->close_pending && g_active_form == form && !ui_text_entry_owner_pending(form->screen)) {
            ui_form_close(form);
        }
        ui_form_release_retired(form);
        if (form->rebuild_pending && form->status == UI_FORM_OK) {
            form->rebuild_pending = 0;
            form_setup(screen);
        }
    }
    if (ui_form_enter(form)) {
        form_render(screen, x, y, mask, tick);
        ui_form_leave(form);
    }
}

static void leased_press(void *screen, void *button) {
    UiForm *form = ui_form_for_screen(screen);
    if (ui_form_enter(form)) {
        form_press(screen, button);
        ui_form_leave(form);
    }
}

static int leased_on_back(void *screen, int reason) {
    UiForm *form = ui_form_for_screen(screen);
    int handled = 1;
    if (ui_form_enter(form)) {
        handled = form_on_back(screen, reason);
        ui_form_leave(form);
    }
    return handled;
}

static void leased_closed(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (ui_form_enter(form)) {
        form_closed(screen);
        ui_form_leave(form);
    }
}

static void leased_mapped(void *screen, int value, int event) {
    UiForm *form = ui_form_for_screen(screen);
    if (ui_form_enter(form)) {
        form_mapped(screen, value, event);
        ui_form_leave(form);
    }
}

static void leased_move(void *screen, int source, int direction) {
    UiForm *form = ui_form_for_screen(screen);
    if (ui_form_enter(form)) {
        form_move(screen, source, direction);
        ui_form_leave(form);
    }
}

static void leased_next(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (ui_form_enter(form)) {
        form_next(screen);
        ui_form_leave(form);
    }
}

static void leased_previous(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (ui_form_enter(form)) {
        form_previous(screen);
        ui_form_leave(form);
    }
}

static void form_created(void *screen) {
    UiForm *form = ui_form_for_screen(screen);
    if (form) {
        form->original_vtable = *static_cast<void **>(screen);
        form->original_owner_vtable =
            *reinterpret_cast<void **>(static_cast<u8 *>(screen) + SCREEN_BUTTON_OWNER_OFFSET);
    }
}

int ui_form_show(UiForm *form) {
    static const UiCustomScreenHooks hooks = {
        .setup = leased_setup,
        .render = leased_render,
        .press = leased_press,
        .on_back = leased_on_back,
        .closed = leased_closed,
        .mapped = leased_mapped,
        .move = leased_move,
        .next = leased_next,
        .previous = leased_previous,
        .created = form_created,
        .touch_down = ui_form_touch_down,
        .touch_release = ui_form_touch_release,
    };
    void *game = nullptr;
    void *client = nullptr;
    if (!form) {
        return 0;
    }

    if (form->parent_screen) {
        game = ui_screen_game(form->parent_screen);
        client = ui_screen_client(form->parent_screen);
    }
    if (!game) {
        game = chat_ui_session_game() ? chat_ui_session_game() : s->host.minecraft_game;
    }
    if (!client && chat_ui_current_screen()) {
        client = ui_screen_client(chat_ui_current_screen());
    }
    if (!game || !client) {
        return 0;
    }

    if (form->status != UI_FORM_OK || form->row_open || form->is_open) {
        ui_form_fail(form, UI_FORM_DECLARATION_ERROR);
        return 0;
    }
    if (!ui_native_clip_install()) {
        ui_form_fail(form, UI_FORM_WIDGET_ERROR);
        return 0;
    }
    form->prev_form = g_active_form;
    g_constructing_form = form;
    g_active_form = form;
    form->is_open = 1;
    form->is_closing = 0;

    if (!ui_custom_screen_push(game, client, &form->vtable, &hooks, &form->held_screen)) {
        g_active_form = form->prev_form;
        g_constructing_form = nullptr;
        form->is_open = 0;
        form->screen = nullptr;
        ui_form_fail(form, UI_FORM_ALLOCATION_ERROR);
        return 0;
    }
    g_constructing_form = nullptr;
    if (form->status != UI_FORM_OK) {
        ui_form_close(form);
        return 0;
    }
    return 1;
}

void ui_form_close(UiForm *form) {
    if (!form || form->is_closing) {
        return;
    }
    int editor_pending = ui_text_entry_owner_pending(form->screen);
    ui_text_entry_cancel_owner(form->screen);
    if (form->is_open) {
        form->destroy_pending = 0;
    }
    if (editor_pending) {
        form->close_pending = 1;
        return;
    }
    if (form->is_open && g_active_form != form) {
        form->close_pending = 1;
        for (UiForm *child = g_active_form; child; child = child->prev_form) {
            if (child->prev_form == form) {
                ui_form_close(g_active_form);
                return;
            }
        }
        return;
    }
    form->close_pending = 0;
    form->is_closing = 1;
    if (form->screen) {
        ui_screen_close(form->screen);
    }
}

void ui_form_destroy(UiForm *form) {
    if (!form) {
        return;
    }
    if (form->dispatch_depth) {
        form->destroy_pending = 1;
        return;
    }
    if (form->is_open) {
        form->destroy_pending = 0;
        ui_form_close(form);
        return;
    }
    form->destroy_pending = 1;
    UiForm *previous = form->prev_form;
    if (!form->closed_called) {
        form->closed_called = 1;
        if (form->on_close) {
            form->dispatch_depth++;
            form->on_close(form, form->user_context);
            form->dispatch_depth--;
        }
    }
    ui_text_entry_cancel_owner(form->screen);
    ui_form_release_retired(form);
    ui_form_release_widgets(form);
    ui_form_release_layout(form);
    ui_native_scrollbar_reset(&form->scrollbar);
    ui_form_header_reset(&form->header);
    for (UiForm **entry = &g_form_registry; *entry; entry = &(*entry)->registry_next) {
        if (*entry == form) {
            *entry = form->registry_next;
            break;
        }
    }
    for (UiForm *child = g_form_registry; child; child = child->registry_next) {
        if (child->prev_form == form) {
            child->prev_form = form->prev_form;
        }
    }
    if (g_active_form == form) {
        g_active_form = form->prev_form;
    }
    if (form->held_screen.object && form->original_vtable) {
        *static_cast<void **>(form->held_screen.object) = form->original_vtable;
        *reinterpret_cast<void **>(static_cast<u8 *>(form->held_screen.object) + SCREEN_BUTTON_OWNER_OFFSET) =
            form->original_owner_vtable;
    }
    /* detach the screen's widgets before releasing our screen reference */
    ui_shared_release(&form->held_screen);
    ui_screen_vtables_destroy(form->vtable);
    if (form->allocated_state) {
        ui_heap_free(form->allocated_state);
    }
    std::destroy_at(form);
    ui_heap_free(form);
    if (previous && previous->close_pending) {
        ui_form_close(previous);
    }
}
