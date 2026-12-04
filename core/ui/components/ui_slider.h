#ifndef NUMC3DS_UI_SLIDER_H
#define NUMC3DS_UI_SLIDER_H

#include "ui_types.h"

struct UiSlider;
int ui_slider_install_hooks();
using UiSliderCallback = void (*)(void *screen, float value, void *user_data);

struct UiSliderSpec {
    int id;
    int x, y, width, height;
    int screen_mask;
    float min_value;
    float max_value;
    float step;
    float initial_value;
    const char *label_key;
    const char *label_text;
    const char *suffix;
    int decimals;
    UiSliderCallback on_change;
    void *user_data;
};

struct UiSlider {
    UiElementView element;
    int id;
    float value;
    float min_val;
    float max_val;
    float step;
    int decimals;
    int dragging;
    char label_base[48];
    char suffix[16];
    char display_text[80];
    UiCachedText text_cache;
    UiSliderCallback on_change;
    void *user_data;
    void *screen;
    void *native_control;
};

UiSlider *ui_slider_create(void *screen, const UiSliderSpec *spec);
void ui_slider_destroy(UiSlider *slider);
void ui_slider_set_value(UiSlider *slider, float value);
void ui_slider_sync_value(UiSlider *slider, float value);
void ui_slider_set_label(UiSlider *slider, const char *label);
float ui_slider_get_value(const UiSlider *slider);
int ui_slider_handle_touch(UiSlider *slider, int touch_x, int touch_y, int touch_down);
int ui_slider_handle_nav(UiSlider *slider, int direction);
void ui_slider_draw(void *screen, UiSlider *slider);

/* native option-row control with discrete values and the game's stop markers, the native Slider keeps its own copy
   of values, and the screen or container frees the shared control */
int ui_stepped_slider_create_shared(void *screen, const int *values, unsigned count, int initial_value,
                                    UiSliderCallback on_change, void *user_data, UiShared *out);
void ui_stepped_slider_set_value(void *control, int value);
int ui_stepped_slider_get_value(const void *control);
int ui_stepped_slider_update_from_position(void *control, float position);

/* native option-row control with a continuous 0..1 position and no stop markers
 * on_change receives the position on every touch move and directional step */
int ui_continuous_slider_create_shared(void *screen, float initial_position, UiSliderCallback on_change,
                                       void *user_data, UiShared *out);
float ui_continuous_slider_get_position(const void *control);

#endif
