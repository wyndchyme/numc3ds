#ifndef NUMC3DS_UI_FORM_SCREEN_H
#define NUMC3DS_UI_FORM_SCREEN_H

#include "rt.h"
#include "ui_layout_math.h"
#include "text_entry_session.h"

struct UiForm;

/* UiForm builds a custom screen, runs its layout, focus, scrolling, and widgets, and frees it when it closes, use
   UiControlSet to add controls to an existing native screen */

enum { UI_FORM_MAX_FIELDS = 192, UI_FORM_MAX_TABS = 6 };
enum UiFormStatus {
    UI_FORM_OK,
    UI_FORM_CAPACITY_ERROR,
    UI_FORM_DECLARATION_ERROR,
    UI_FORM_ALLOCATION_ERROR,
    UI_FORM_WIDGET_ERROR,
    UI_FORM_LAYOUT_ERROR
};

enum UiFormScrollMode { UI_FORM_SCROLL_AUTO, UI_FORM_SCROLL_DISABLED };
enum UiFormCardTitleMode { UI_FORM_CARD_TITLE_ELLIPSIS, UI_FORM_CARD_TITLE_MARQUEE };
struct UiFormCardOptions {
    int footer_height{};
    unsigned collapsed_description_lines;
    const char *fallback_icon;
    int fallback_resource_type;
    int fallback_source_width, fallback_source_height;
    UiFormCardTitleMode title_mode;
    int compact{};
    int marquee_subtitle{};
    const char *subtitle_prefix{};
};
struct UiFormStyle {
    Color background;
    Color header_background;
    Color header_text;
    Color label_text;
    Color value_text;
    Color error_text;
    Color button_text;
    Color pressed_text;
    Color inactive_text;
    Color focus;
    Color field_border;
    Color field_shadow;
    Color field_input;
    Color field_output;
    Color field_top_edge;
    Color field_top_shadow;
    Color field_top_highlight;
    Color field_bottom_highlight;
    Color field_bottom_shadow;
    Color field_bottom_edge;
    int margin;
    int content_top;
    int row_spacing;
    int column_spacing;
    int control_height;
    int button_height;
    int label_gap;
    int line_height;
    int header_height;
    int footer_y;
    int footer_height;
    int error_height;
    int scrollbar_width;
    int scrollbar_gap;
    int footer_margin{};
    int header_on_bottom{};
    int reserve_scrollbar{};
    int content_inset{};
    int footer_content_gap{};
    int footer_top{};
    Color footer_background{};
    int header_left_aligned{};
    /* Overrides the bottom content inset when there are no footer actions */
    int content_bottom_inset{};
    int center_content{};
};

extern UiFormStyle ui_form_style_standard;
extern UiFormStyle ui_form_style_compact;
extern UiFormStyle ui_form_style_options;
extern UiFormStyle ui_form_style_world;

void ui_form_set_style(UiForm *form, const UiFormStyle *style);
void ui_form_set_scroll_mode(UiForm *form, UiFormScrollMode mode);
UiFormStatus ui_form_status(const UiForm *form);
int ui_form_begin_row(UiForm *form, unsigned columns, int spacing);
int ui_form_end_row(UiForm *form);
void ui_form_set_enabled(UiForm *form, int field_id, int enabled);
void ui_form_set_visible(UiForm *form, int field_id, int visible);
void ui_form_set_focus(UiForm *form, int field_id);
int ui_form_get_focus(UiForm *form);
/* field IDs override geometric navigation. -1 uses geometry, disabled or hidden targets also fall back to
   geometry, links survive form rebuilds */
void ui_form_set_navigation_links(UiForm *form, int field_id, int up_id, int down_id, int left_id, int right_id);
void ui_form_set_trailing_text(UiForm *form, int field_id, const char *text);
void ui_form_set_icon_resource_type(UiForm *form, int field_id, int resource_type);
void ui_form_set_card_expanded(UiForm *form, int field_id, int expanded);
/* defaults: no footer/fallback, two collapsed description lines, ellipsis, Options are copied. fallback_icon
   must outlive the field, like its icon */
void ui_form_set_card_options(UiForm *form, int field_id, const UiFormCardOptions *options);
void ui_form_anchor_control(UiForm *form, int field_id, int parent_id, UiRect bounds);

using UiFormActionFn = void (*)(UiForm *form, void *context);
using UiFormButtonFn = void (*)(UiForm *form, void *context, int button_id);
using UiFormValidateFn = int (*)(UiForm *form, void *context, char *err_msg, unsigned err_capacity);
using UiFormTopRenderFn = void (*)(UiForm *form, void *screen, void *context);
using UiFormFieldChangedFn = void (*)(UiForm *form, void *context, int field_id);
using UiFormClosedFn = void (*)(UiForm *form, void *context);
using UiFormBackFn = int (*)(UiForm *form, void *context);
using UiFormTextGetFn = const char *(*)(void *context);
using UiFormTextSetFn = void (*)(void *context, const char *text);

struct UiFormFieldLayout {
    UiRect control;
    UiRect caption;
    float caption_scale;
};

/* fixed bottom-screen coordinates require scrolling disabled */
void ui_form_set_field_layout(UiForm *form, int field_id, UiFormFieldLayout layout);

/* owner_screen may be null */
UiForm *ui_form_create(void *owner_screen, const char *title);
void ui_form_set_title(UiForm *form, const char *title);
void ui_form_set_header_note(UiForm *form, const char *text);

/* optional state buffer allocated with the form and freed on form destruction */
void *ui_form_alloc_state(UiForm *form, unsigned size);
void ui_form_set_context(UiForm *form, void *context);
void *ui_form_get_context(UiForm *form);
const char *ui_form_get_title(UiForm *form);
void *ui_form_screen(UiForm *form);

int ui_form_text(UiForm *form, const char *label, char *buffer, unsigned max_length);
int ui_form_text_callbacks(UiForm *form, const char *label, unsigned max_length, UiFormTextGetFn get,
                           UiFormTextSetFn set, void *context);
int ui_form_int(UiForm *form, const char *label, int *value, int min_val, int max_val);
int ui_form_u16(UiForm *form, const char *label, u16 *value, int min_val, int max_val);
int ui_form_switch(UiForm *form, const char *label, int *value);
int ui_form_checkbox(UiForm *form, const char *label, int *value);
int ui_form_switch_u8(UiForm *form, const char *label, u8 *value);
int ui_form_slider(UiForm *form, const char *label, float *value, float min_val, float max_val, float step,
                   const char *suffix);
int ui_form_slider_decimals(UiForm *form, const char *label, float *value, float min_val, float max_val, float step,
                            const char *suffix, int decimals);
int ui_form_cycle(UiForm *form, const char *label, int *value, const char *const *options, unsigned option_count);
int ui_form_cycle_u8(UiForm *form, const char *label, u8 *value, const char *const *options, unsigned option_count);
int ui_form_dropdown(UiForm *form, const char *label, int *value, const char *const *options, unsigned option_count);
int ui_form_dropdown_u8(UiForm *form, const char *label, u8 *value, const char *const *options, unsigned option_count);
int ui_form_button(UiForm *form, const char *label, int button_id, UiFormButtonFn on_press);
int ui_form_card(UiForm *form, const char *name, const char *description, const char *icon, int source_width,
                 int source_height, int button_id, UiFormButtonFn on_press);
int ui_form_button_icon(UiForm *form, const char *label, int button_id, UiFormButtonFn on_press, const char *resource,
                        int source_x, int source_y, int source_w, int source_h, int icon_w, int icon_h, int icon_right);
void ui_form_set_icon(UiForm *form, int field_id, const char *resource, int source_x, int source_y, int source_w,
                      int source_h, int icon_w, int icon_h, int icon_right);
int ui_form_spacer(UiForm *form, int height);

int ui_form_label(UiForm *form, const char *text);
int ui_form_label_colored(UiForm *form, const char *text, const Color *color);
int ui_form_label_cb(UiForm *form, UiFormTextGetFn get, void *context, const Color *color);

int ui_form_paragraph(UiForm *form, const char *text);
int ui_form_paragraph_colored(UiForm *form, const char *text, const Color *color);
int ui_form_paragraph_cb(UiForm *form, UiFormTextGetFn get, void *context, const Color *color);

int ui_form_item(UiForm *form, int item_id, int count, int aux, const char *label);
int ui_form_sprite(UiForm *form, const char *resource, int source_x, int source_y, int source_width, int source_height,
                   int width, int height, const char *label);

using UiFormTabChangedFn = void (*)(UiForm *form, int tab_index, void *context);

int ui_form_add_tab(UiForm *form, const char *label);
void ui_form_set_current_tab(UiForm *form, int tab_index);
int ui_form_get_current_tab(UiForm *form);
void ui_form_set_on_tab_changed(UiForm *form, UiFormTabChangedFn on_tab_changed);

void ui_form_set_compact(UiForm *form, int compact);
void ui_form_set_background(UiForm *form, const Color *color);
void ui_form_set_button_layout(UiForm *form, int margin, int top, int height, int spacing);
void ui_form_set_column(UiForm *form, int column); /* 0: full width, 1: left half, 2: right half */
void ui_form_set_multiline(UiForm *form, int field_id, int multiline);
void ui_form_set_keyboard_flags(UiForm *form, int field_id, unsigned flags);
void ui_form_set_text_filter(UiForm *form, int field_id, UiTextEntryFilter filter, void *context);
int ui_form_last_id(UiForm *form);

void ui_form_set_top_render(UiForm *form, UiFormTopRenderFn top_render);
/* a mapped controller action shown beside Select and Back on the top screen */
void ui_form_set_shortcut(UiForm *form, const char *binding, int glyph, const char *label, UiFormActionFn on_press);
void ui_form_set_on_change(UiForm *form, UiFormFieldChangedFn on_change);
void ui_form_set_on_close(UiForm *form, UiFormClosedFn on_close);
void ui_form_set_on_back(UiForm *form, UiFormBackFn on_back);

void ui_form_clear_fields(UiForm *form);
void ui_form_clear_actions(UiForm *form);
int ui_form_rebuild(UiForm *form);

void *ui_form_get_widget(UiForm *form, int field_id);
void ui_form_set_button_color(UiForm *form, int field_id, const Color *color);

void ui_form_set_error(UiForm *form, const char *error);

void ui_form_action_left(UiForm *form, const char *label, UiFormActionFn on_press);
void ui_form_action_right(UiForm *form, const char *label, UiFormActionFn on_press);
void ui_form_set_action_enabled(UiForm *form, int right, int enabled);

void ui_form_set_validator(UiForm *form, UiFormValidateFn validate);

int ui_form_show(UiForm *form);
void ui_form_close(UiForm *form);
void ui_form_destroy(UiForm *form);

UiForm *ui_form_active();

#endif
