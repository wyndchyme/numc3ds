#ifndef NUMC3DS_UI_FORM_INTERNAL_H
#define NUMC3DS_UI_FORM_INTERNAL_H
#include "internal.h"
#include "seams.h"
#include "spatial_nav.h"
#include "state.h"
#include "text_entry_session.h"
#include "ui_controls.h"
#include "ui_dropdown.h"
#include "ui_form_screen.h"
#include "ui_form_fields.h"
#include "ui_input.h"
#include "ui_form_style.h"
#include "ui_native_scrollbar.h"
#include "ui_native_clip.h"
#include "ui_localize.h"
#include "ui_runtime.h"
#include "ui_screen_vtables.h"
#include "ui_seam_bridge.h"
#include "ui_slider.h"
#include "ui_sprite.h"
#include "ui_text_layout.h"
#include "ui_text_marquee.h"
using ItemInstanceIdCountAuxCtorFn = void (*)(void *, int, int, int);
using ItemInstanceDtorFn = void (*)(void *);

enum {
    UI_FORM_TAB_BASE_ID = 0x7D0,
    UI_FORM_ACTION_LEFT_ID = 0x7E0,
    UI_FORM_ACTION_RIGHT_ID = 0x7E1,
    UI_FORM_FIELD_BASE_ID = 0x7E2
};

enum UiFormFieldKind {
    UI_FORM_FIELD_TEXT,
    UI_FORM_FIELD_TEXT_CB,
    UI_FORM_FIELD_INT,
    UI_FORM_FIELD_U16,
    UI_FORM_FIELD_SWITCH,
    UI_FORM_FIELD_SLIDER,
    UI_FORM_FIELD_CYCLE,
    UI_FORM_FIELD_DROPDOWN,
    UI_FORM_FIELD_BUTTON,
    UI_FORM_FIELD_LABEL,
    UI_FORM_FIELD_PARAGRAPH,
    UI_FORM_FIELD_ITEM,
    UI_FORM_FIELD_SPRITE,
    UI_FORM_FIELD_SPACER,
    UI_FORM_FIELD_CARD,
    UI_FORM_FIELD_CHECKBOX
};

struct UiFormField {
    int id;
    unsigned generation;
    int row;
    unsigned row_column;
    unsigned row_columns;
    int row_spacing;
    int enabled;
    int visible;
    UiRect logical;
    int has_fixed_layout;
    UiFormFieldLayout fixed_layout;
    UiRect label_rect;
    UiRect icon_rect;
    unsigned cache_base;
    unsigned cache_count;
    unsigned line_count;
    char *prepared_text;
    unsigned prepared_capacity;
    unsigned lines_capacity;
    char *source_label;
    char native_label[96];
    int preferred_width;
    char (*lines)[152];
    UiFormFieldKind kind;
    char label[64];
    void *buffer;
    unsigned max_length;
    int min_val, max_val;
    float min_f, max_f, step_f;
    const char *suffix;
    const char *card_description;
    const char *card_icon;
    UiFormCardOptions card_options;
    UiTextMarquee *card_marquee;
    UiTextMarquee *card_subtitle_marquee;
    int card_title_width;
    int card_subtitle_inset;
    char trailing_text[32];
    int card_expanded;
    int anchor_id;
    UiRect anchor_bounds;
    int nav_up, nav_down, nav_left, nav_right;
    int decimals;
    const char *const *cycle_options;
    unsigned cycle_count;
    const char *const *dropdown_options;
    unsigned dropdown_count;
    UiFormButtonFn on_button;
    UiFormTextGetFn text_get;
    UiFormTextSetFn text_set;
    void *cb_context;
    int column;
    int is_u8;
    int multiline;
    unsigned keyboard_flags;
    UiTextEntryFilter text_filter;
    void *text_filter_context;
    int x;
    int y;
    int width;
    int height;
    void *button_obj;
    UiShared shared;

    int tab_index;

    Color text_color;
    int has_custom_color;

    int item_id;
    int item_count;
    int item_aux;
    char sprite_resource[64];
    int sprite_resource_type;
    int sprite_source_x, sprite_source_y;
    int sprite_source_w, sprite_source_h;
    void *sprite_obj;
    int sprite_origin_x;
    int sprite_origin_y;
    int has_icon;
    int icon_w, icon_h;
    int icon_right;
};

inline UiFormField &UiFormFields::operator[](unsigned index) noexcept {
    return pages[index / fields_per_page][index % fields_per_page];
}

inline const UiFormField &UiFormFields::operator[](unsigned index) const noexcept {
    return pages[index / fields_per_page][index % fields_per_page];
}

struct UiFormAction {
    char label[32];
    UiFormActionFn on_press;
    void *button_obj;
    UiShared button_shared;
    int disabled;
};

struct UiFormTab {
    char label[32];
    int id;
    void *button_obj;
    int x, y, width, height;
};

struct UiFormRetired {
    UiFormRetired *next;
    unsigned count;
    UiFormFields fields;
    void *left_action;
    void *right_action;
};

struct UiForm {
    UiForm *prev_form;
    void *screen;
    void *parent_screen;
    void *vtable;
    void *original_vtable;
    void *original_owner_vtable;
    UiShared held_screen;
    char title[64];
    char error[96];
    UiFormFields fields;
    unsigned field_count;
    UiFormAction left_action;
    UiFormAction right_action;
    UiSpatialGraph spatial;
    UiMenuBindings input_bindings;
    UiFormHeader header;
    UiCachedText *text_cache;
    unsigned text_cache_count;
    UiCachedText error_cache;
    UiCachedText header_note_cache;
    char header_note[64];
    UiFormStyle style;
    bool uses_pack_colors;
    UiFormStatus status;
    UiFormScrollMode scroll_mode;
    UiRect viewport;
    UiNativeScrollbar scrollbar;
    int content_height[UI_FORM_MAX_TABS];
    int scroll_offset[UI_FORM_MAX_TABS];
    int focus_id[UI_FORM_MAX_TABS];
    unsigned generation;
    unsigned edit_generation;
    int edit_id;
    unsigned dispatch_depth;
    int rebuild_pending;
    int destroy_pending;
    int close_pending;
    int layout_dirty;
    int row_open;
    int next_row;
    int declared_row;
    unsigned row_columns;
    unsigned row_column;
    int row_spacing;
    int touch_was_down;
    int touch_ready;
    int touch_release_pending;
    int touch_start_y;
    int touch_start_x;
    int touch_target_id;
    unsigned touch_generation;
    int touch_previous_y;
    int touch_x;
    int touch_y;
    int touch_slider_id;
    int touch_scrolling;
    int touch_in_content;
    UiDropdownListener dropdown_listener;
    UiForm *registry_next;
    UiFormRetired *retired;
    void *measured_font;
    UiFormValidateFn validator;
    UiFormTopRenderFn top_render;
    char shortcut_binding_name[48];
    char shortcut_label[64];
    int shortcut_binding;
    int shortcut_glyph;
    UiFormActionFn shortcut;
    UiFormFieldChangedFn on_change;
    UiFormClosedFn on_close;
    UiFormBackFn on_back;
    int closed_called;
    void *user_context;
    void *allocated_state;
    int is_open;
    int is_closing;
    int current_column;
    int active_dropdown_id;

    UiFormTab tabs[UI_FORM_MAX_TABS];
    unsigned tab_count;
    int current_tab;
    int declared_tab;
    UiFormTabChangedFn on_tab_changed;
};

/* returns the next field slot, allocating its page; nullptr marks the form failed */
UiFormField *allocate_field(UiForm *form);
void init_field(UiForm *form, UiFormField *f, UiFormFieldKind kind, const char *label);
void form_dropdown_changed(void *listener, int id);
void form_dropdown_toggled(void *listener, void *control, int expanded);
void on_field_edited(void *context, const char *text, int accepted);
void form_open_field_editor(UiForm *form, UiFormField *field);
void form_draw_cached(UiForm *form, unsigned idx, const char *txt, int x, int y);
void form_draw_cached_col(UiForm *form, unsigned idx, const char *txt, int x, int y, const Color *col);
void form_setup(void *screen);
void form_switch_tab(UiForm *form, int new_tab);
void ui_form_sync_tab(UiForm *form);
void form_render(void *screen, int touch_x, int touch_y, int mask, float tick);
void form_trigger_action(UiForm *form, UiFormAction *act);
void form_activate_field(UiForm *form, UiFormField *f);
void form_press(void *screen, void *button_obj);
int form_on_back(void *screen, int reason);
void form_execute_selection(UiForm *form);
void form_sync_screen_selection(UiForm *form);
void form_mapped(void *screen, int value, int event);
void form_move(void *screen, int source, int direction);
void form_closed(void *screen);
void form_next(void *screen);
void form_previous(void *screen);

struct UiFormWidgetOps {
    int interactive;
    int (*measure)(UiForm *form, UiFormField *field);
    void (*activate)(UiForm *form, UiFormField *field, int native_event);
    int (*create)(UiForm *form, UiFormField *field);
    void (*update)(UiForm *form, UiFormField *field);
    void (*touch)(UiForm *form, UiFormField *field, int touch_x, int touch_y, int touch_down);
    void (*draw)(UiForm *form, UiFormField *field, int touch_x, int touch_y);
    void (*destroy)(UiForm *form, UiFormField *field);
};

extern UiForm *g_form_registry;
extern UiForm *g_constructing_form;
extern UiForm *g_active_form;
UiForm *ui_form_for_screen(void *screen);
int ui_form_enter(UiForm *form);
void ui_form_leave(UiForm *form);
void ui_form_fail(UiForm *form, UiFormStatus status);
void ui_form_release_widgets(UiForm *form);
void ui_form_release_retired(UiForm *form);
void ui_form_draw_sprite(UiFormField *field);
void ui_form_release_layout(UiForm *form);
int ui_form_refresh_content(UiForm *form);
int ui_form_prepare_layout(UiForm *form);
int ui_form_apply_field_layout(UiForm *form, UiFormField *field);
void ui_form_draw_field_caption(UiForm *form, UiFormField *field);
int ui_form_measure_paragraph(UiForm *form, UiFormField *field);
int ui_form_measure_label(UiForm *form, UiFormField *field);
int ui_form_measure_item(UiForm *form, UiFormField *field);
int ui_form_measure_decoration(UiForm *form, UiFormField *field);
int ui_form_measure_button(UiForm *form, UiFormField *field);
int ui_form_measure_control(UiForm *form, UiFormField *field);
void ui_form_activate_editor(UiForm *form, UiFormField *field, int native_event);
void ui_form_activate_switch(UiForm *form, UiFormField *field, int native_event);
void ui_form_activate_cycle(UiForm *form, UiFormField *field, int native_event);
void ui_form_activate_button(UiForm *form, UiFormField *field, int native_event);
void ui_form_activate_dropdown(UiForm *form, UiFormField *field, int native_event);
void ui_form_activate_noop(UiForm *form, UiFormField *field, int native_event);
void ui_form_apply_scroll(UiForm *form);
void ui_form_reveal_focus(UiForm *form);
int ui_form_widget_interactive(const UiFormField *field);
const UiFormWidgetOps *ui_form_widget_ops(UiFormFieldKind kind);
void ui_form_native_move_widget(UiForm *form, UiFormField *field);
void ui_form_draw_header(UiForm *form);
void ui_form_draw_field_background(UiForm *form, UiFormField *field);
void ui_form_draw_focus(UiForm *form, UiFormField *field);
void ui_form_update_touch(UiForm *form, int x, int y);
void ui_form_complete_touch(UiForm *form, int released);
int ui_form_owns_touch(const UiFormField *field);
void ui_form_touch_down(void *screen, int x, int y);
void ui_form_touch_release(void *screen, int x, int y);
void ui_form_format_integer(char *text, unsigned capacity, int value);
void ui_form_composed_label(UiForm *form, UiFormField *field, char *text, unsigned capacity);

extern const Color white_color;
extern UiDropdownListener form_dropdown_listener;
#endif
