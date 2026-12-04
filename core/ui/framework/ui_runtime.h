#ifndef NUMC3DS_UI_RUNTIME_H
#define NUMC3DS_UI_RUNTIME_H

#include "ui_types.h"
#include "ui_input.h"

void *ui_screen_game(void *screen);
/* the first client's level, or nullptr outside a world */
void *ui_game_level(void *game);
void *ui_screen_level(void *screen);
void *ui_screen_client(void *screen);
void *ui_screen_font(void *screen);
void *ui_game_small_font(void *screen);
void *ui_screen_button_owner(void *screen);
void *ui_ingame_pause_button(void *screen);
int ui_ingame_hud_ready(void *screen);
int ui_resources_ready();
void ui_element_set_visible(void *element, int visible);
void ui_element_set_screen(void *element, int screen_mask);
void ui_element_copy_horizontal_bounds(void *target, const void *source);
void *ui_option_item_first_child(void *item);
const char *ui_option_item_label(void *item);
int ui_button_id(void *button);
void ui_screen_add_button(void *screen, UiShared *button);
void ui_screen_remove_button(void *screen, void *object);
void ui_screen_add_tab(void *screen, UiShared *tab_button);
int ui_screen_selected_tab(void *screen);
unsigned ui_screen_tab_count(void *screen);
void ui_screen_add_selectable(void *screen, void *object);
void ui_screen_set_selection(void *screen, unsigned index);
void ui_screen_clear_selection(void *screen);
int ui_screen_select_object(void *screen, void *object);
void *ui_screen_selected(void *screen);
enum { UI_NAV_UP = 1, UI_NAV_DOWN = 2, UI_NAV_LEFT = 3, UI_NAV_RIGHT = 4 };
int ui_screen_navigate(void *screen, int direction);
void ui_container_add_shared(void *container, UiShared *child, int end_row);
unsigned ui_container_child_count(void *container);
void ui_int_vector_push(void *vector, int value);
int ui_container_bvec_get(void *container, unsigned idx);
void ui_container_bvec_set(void *container, unsigned idx, int val);
void ui_container_bvec_truncate(void *container, unsigned count);
int ui_grid_move_appended_row_before(void *container, UiIntVector *rows, void *first, void *second, void *target);
void ui_shared_release(UiShared *shared);

void *ui_grid_screen_container(void *screen);
UiIntVector *ui_grid_screen_row_widths(void *screen);
void ui_grid_screen_set_selected_child(void *screen, int child, int row, int col);
int ui_grid_screen_select_child(void *screen, int child);
void ui_grid_screen_set_active(void *screen, int active);
int ui_grid_screen_select_button(void *screen, void *button);

void ui_present_schedule_pop(void *chooser, int count);
void ui_present_schedule_saving_screen(void *chooser, int clear);

/* creates one reference that the caller releases, without registering it with a screen */
int ui_create_button_shared(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                            int screen_mask, UiShared *out);
void *ui_create_button(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                       int screen_mask);
void *ui_create_grid_button(void *screen, int id, int x, int y, int width, int height, const char *label, int visible,
                            int screen_mask);
void *ui_create_grid_button_extended(void *screen, int id, int x, int y, int width, int height, const char *label,
                                     int visible, int screen_mask, unsigned size);
void *ui_create_hud_button(void *screen, int id, int x, int y, int width, int height, int visible, int chat_icon);
void ui_button_set_label(void *button, const char *label);
void ui_button_set_latched(void *button, int latched);
void ui_button_set_manual_render(void *button, int manual);
void ui_button_set_text_color(void *button, const Color *color);
void ui_button_set_background_resource(void *button, const char *resource, int resource_type);
void ui_play_button_sound(void *screen);
void ui_button_draw_native(void *screen, void *button, int touch_x, int touch_y);
void ui_mesh_cache_reset(UiMeshCache *cache);
void *ui_buttons_draw_native_cached(UiMeshCache *cache, void **buttons, unsigned count, void *pressed);
void ui_button_draw_background_cached(UiMeshCache *cache, void *button, int pressed);
void ui_button_draw_highlight(void *screen, void *button);
const char *ui_button_label(void *button);
void ui_fill(void *screen, int x1, int y1, int x2, int y2, const Color *color);
void ui_cached_text_set(void *screen, UiCachedText *cache, const char *text);
void ui_cached_text_set_font(void *font, UiCachedText *cache, const char *text);
void ui_cached_text_draw(void *screen, UiCachedText *cache, float x, float y, float shadow_offset, const Color *color);
int ui_cached_text_width_scaled(void *screen, UiCachedText *cache, float scale);
void ui_cached_text_draw_scaled(void *screen, UiCachedText *cache, float x, float y, float shadow_offset, float scale,
                                const Color *color);
void ui_cached_text_reset(UiCachedText *cache);
int ui_text_width(void *screen, const char *text);
int ui_create_world_switch_shared(void *screen, int enabled, int id, UiShared *shared);
/* Adopts a previously unowned object when shared is non-null, including on failure */
int ui_shared_from_object(void *object, UiShared *shared);
void *ui_create_option_label(void *screen, const char *text);
void ui_option_label_set_shadow(void *label, int enabled);
void ui_warning_set_message(void *warning, const char *message);
#include "spatial_nav.h"

int ui_dispatch_move_input(void *screen, int direction, UiSpatialGraph *spatial);

#endif
