#ifndef NUMC3DS_UI_CONTROLS_H
#define NUMC3DS_UI_CONTROLS_H

#include "ui_slider.h"
#include "ui_widgets.h"

enum {
    UI_SCREEN_TOP_WIDTH = 400,
    UI_SCREEN_BOTTOM_WIDTH = 320,
    UI_SCREEN_HEIGHT = 240,
};

enum {
    UI_SCREEN_GRID_ITEM = 0x40,
    UI_SCREEN_DEFAULT = UI_SCREEN_BOTTOM,
};

enum {
    UI_AUTO_COORD = -1000,
    UI_AUTO_LEFT = -1001,
    UI_AUTO_RIGHT = -1002,
    UI_AUTO_CENTER = -1003,
};

enum { UI_CONTROL_CAPACITY = 52 };

enum UiControlKind {
    UI_CTRL_BUTTON,
    UI_CTRL_GRID_BUTTON,
    UI_CTRL_SWITCH,
    UI_CTRL_LABEL,
    UI_CTRL_SLIDER,
    UI_CTRL_DROPDOWN,
    UI_CTRL_TAB,
    UI_CTRL_CYCLE,
    UI_CTRL_REMAP,
    UI_CTRL_TEXT_INPUT
};

using UiControlCallback = void (*)(void *screen, void *control_object);

struct UiControlSpec {
    int id;
    UiControlKind kind;
    const char *label_key{};
    const char *label_text;
    int x{}, y{}, width{}, height{};
    int visible{};
    int screen_mask{};
    int initial_value{};
    float initial_float{};
    float min_value{};
    float max_value{};
    float step{};
    const char *format_string{};
    const char *const *cycle_options{};
    unsigned cycle_count{};
    void *bound_val{};
    unsigned text_buffer_capacity{};
    UiControlCallback on_press{};
    const void *native_seam{};
    void *user_data{};
    int floating{};
    const Color *text_color{};
    int label_shadow{};
};

struct UiControlInstance {
    const UiControlSpec *spec;
    void *object;
    UiShared shared;
    u8 adopted;
    u8 screen_attached;
};

/* UiControlSet borrows an existing native screen and leaves its container lifecycle alone, UiForm builds whole
   screens with flow layout and scrolling */
struct UiControlSet {
    const UiControlSpec *specs;
    unsigned spec_count;
    UiControlInstance instances[UI_CONTROL_CAPACITY]{};
    unsigned instance_count{};
    void *screen{};
    void *context{};
    int layout_x{};
    int layout_y{};
    int layout_spacing{};
};

int ui_controls_build(void *screen, UiControlSet *set);
void ui_controls_destroy(UiControlSet *set);
int ui_controls_dispatch(UiControlSet *set, void *button_or_event);
void *ui_controls_find(const UiControlSet *set, int id);
const UiControlSpec *ui_controls_spec(const UiControlSet *set, int id);
const UiShared *ui_controls_shared(const UiControlSet *set, int id);
void ui_controls_release_shared(UiControlSet *set, int id);
void ui_controls_adopt(UiControlSet *set, int id);
void ui_controls_set_context(UiControlSet *set, void *context);
void ui_controls_sync_cycle_label(UiControlSet *set, int id);
void ui_controls_relocalize(UiControlSet *set);

#define UI_BUTTON(id_, text_, on_press_) \
    {.id = (id_),                        \
     .kind = UI_CTRL_BUTTON,             \
     .label_text = (text_),              \
     .x = UI_AUTO_COORD,                 \
     .y = UI_AUTO_COORD,                 \
     .width = 0,                         \
     .height = 0,                        \
     .visible = 1,                       \
     .screen_mask = UI_SCREEN_DEFAULT,   \
     .on_press = (on_press_)}

#define UI_BUTTON_KEY(id_, key_, on_press_) \
    {.id = (id_),                           \
     .kind = UI_CTRL_BUTTON,                \
     .label_key = (key_),                   \
     .x = UI_AUTO_COORD,                    \
     .y = UI_AUTO_COORD,                    \
     .width = 0,                            \
     .height = 0,                           \
     .visible = 1,                          \
     .screen_mask = UI_SCREEN_DEFAULT,      \
     .on_press = (on_press_)}

#define UI_BUTTON_LEFT(id_, text_, on_press_) \
    {.id = (id_),                             \
     .kind = UI_CTRL_BUTTON,                  \
     .label_text = (text_),                   \
     .x = UI_AUTO_LEFT,                       \
     .y = UI_AUTO_COORD,                      \
     .width = 148,                            \
     .height = 0,                             \
     .visible = 1,                            \
     .screen_mask = UI_SCREEN_DEFAULT,        \
     .on_press = (on_press_)}

#define UI_BUTTON_RIGHT(id_, text_, on_press_) \
    {.id = (id_),                              \
     .kind = UI_CTRL_BUTTON,                   \
     .label_text = (text_),                    \
     .x = UI_AUTO_RIGHT,                       \
     .y = UI_AUTO_COORD,                       \
     .width = 148,                             \
     .height = 0,                              \
     .visible = 1,                             \
     .screen_mask = UI_SCREEN_DEFAULT,         \
     .on_press = (on_press_)}

#define UI_SWITCH(id_, text_, bound_val_) \
    {.id = (id_),                         \
     .kind = UI_CTRL_SWITCH,              \
     .label_text = (text_),               \
     .x = UI_AUTO_COORD,                  \
     .y = UI_AUTO_COORD,                  \
     .width = 0,                          \
     .height = 24,                        \
     .visible = 1,                        \
     .screen_mask = UI_SCREEN_DEFAULT,    \
     .bound_val = (void *)(bound_val_)}

#define UI_CYCLE(id_, text_, options_, count_, bound_val_) \
    {.id = (id_),                                          \
     .kind = UI_CTRL_CYCLE,                                \
     .label_text = (text_),                                \
     .x = UI_AUTO_COORD,                                   \
     .y = UI_AUTO_COORD,                                   \
     .width = 0,                                           \
     .height = 0,                                          \
     .visible = 1,                                         \
     .screen_mask = UI_SCREEN_DEFAULT,                     \
     .cycle_options = (options_),                          \
     .cycle_count = (count_),                              \
     .bound_val = (void *)(bound_val_)}

#define UI_CYCLE_EX(id_, text_, options_, count_, bound_val_, on_press_) \
    {.id = (id_),                                                        \
     .kind = UI_CTRL_CYCLE,                                              \
     .label_text = (text_),                                              \
     .x = UI_AUTO_COORD,                                                 \
     .y = UI_AUTO_COORD,                                                 \
     .width = 0,                                                         \
     .height = 0,                                                        \
     .visible = 1,                                                       \
     .screen_mask = UI_SCREEN_DEFAULT,                                   \
     .cycle_options = (options_),                                        \
     .cycle_count = (count_),                                            \
     .bound_val = (void *)(bound_val_),                                  \
     .on_press = (on_press_)}

#define UI_CYCLE_LEFT(id_, text_, options_, count_, bound_val_) \
    {.id = (id_),                                               \
     .kind = UI_CTRL_CYCLE,                                     \
     .label_text = (text_),                                     \
     .x = UI_AUTO_LEFT,                                         \
     .y = UI_AUTO_COORD,                                        \
     .width = 148,                                              \
     .height = 0,                                               \
     .visible = 1,                                              \
     .screen_mask = UI_SCREEN_DEFAULT,                          \
     .cycle_options = (options_),                               \
     .cycle_count = (count_),                                   \
     .bound_val = (void *)(bound_val_)}

#define UI_CYCLE_RIGHT(id_, text_, options_, count_, bound_val_) \
    {.id = (id_),                                                \
     .kind = UI_CTRL_CYCLE,                                      \
     .label_text = (text_),                                      \
     .x = UI_AUTO_RIGHT,                                         \
     .y = UI_AUTO_COORD,                                         \
     .width = 148,                                               \
     .height = 0,                                                \
     .visible = 1,                                               \
     .screen_mask = UI_SCREEN_DEFAULT,                           \
     .cycle_options = (options_),                                \
     .cycle_count = (count_),                                    \
     .bound_val = (void *)(bound_val_)}

#define UI_SLIDER(id_, text_, min_, max_, step_, init_) \
    {.id = (id_),                                       \
     .kind = UI_CTRL_SLIDER,                            \
     .label_text = (text_),                             \
     .x = UI_AUTO_COORD,                                \
     .y = UI_AUTO_COORD,                                \
     .width = 0,                                        \
     .height = 0,                                       \
     .visible = 1,                                      \
     .screen_mask = UI_SCREEN_DEFAULT,                  \
     .min_value = (min_),                               \
     .max_value = (max_),                               \
     .step = (step_),                                   \
     .initial_float = (init_)}

#define UI_SLIDER_SUFFIX(id_, text_, min_, max_, step_, init_, suffix_) \
    {.id = (id_),                                                       \
     .kind = UI_CTRL_SLIDER,                                            \
     .label_text = (text_),                                             \
     .x = UI_AUTO_COORD,                                                \
     .y = UI_AUTO_COORD,                                                \
     .width = 0,                                                        \
     .height = 0,                                                       \
     .visible = 1,                                                      \
     .screen_mask = UI_SCREEN_DEFAULT,                                  \
     .min_value = (min_),                                               \
     .max_value = (max_),                                               \
     .step = (step_),                                                   \
     .initial_float = (init_),                                          \
     .format_string = (suffix_)}

#define UI_SLIDER_LEFT(id_, text_, min_, max_, step_, init_) \
    {.id = (id_),                                            \
     .kind = UI_CTRL_SLIDER,                                 \
     .label_text = (text_),                                  \
     .x = UI_AUTO_LEFT,                                      \
     .y = UI_AUTO_COORD,                                     \
     .width = 148,                                           \
     .height = 0,                                            \
     .visible = 1,                                           \
     .screen_mask = UI_SCREEN_DEFAULT,                       \
     .min_value = (min_),                                    \
     .max_value = (max_),                                    \
     .step = (step_),                                        \
     .initial_float = (init_)}

#define UI_SLIDER_RIGHT(id_, text_, min_, max_, step_, init_) \
    {.id = (id_),                                             \
     .kind = UI_CTRL_SLIDER,                                  \
     .label_text = (text_),                                   \
     .x = UI_AUTO_RIGHT,                                      \
     .y = UI_AUTO_COORD,                                      \
     .width = 148,                                            \
     .height = 0,                                             \
     .visible = 1,                                            \
     .screen_mask = UI_SCREEN_DEFAULT,                        \
     .min_value = (min_),                                     \
     .max_value = (max_),                                     \
     .step = (step_),                                         \
     .initial_float = (init_)}

#define UI_TEXT_INPUT(id_, text_, bound_buf_) \
    {.id = (id_),                             \
     .kind = UI_CTRL_TEXT_INPUT,              \
     .label_text = (text_),                   \
     .x = UI_AUTO_COORD,                      \
     .y = UI_AUTO_COORD,                      \
     .width = 0,                              \
     .height = 0,                             \
     .visible = 1,                            \
     .screen_mask = UI_SCREEN_DEFAULT,        \
     .bound_val = (void *)(bound_buf_)}

#define UI_LABEL(id_, text_) \
    {.id = (id_),            \
     .kind = UI_CTRL_LABEL,  \
     .label_text = (text_),  \
     .x = UI_AUTO_COORD,     \
     .y = UI_AUTO_COORD,     \
     .width = 0,             \
     .height = 20,           \
     .visible = 1,           \
     .screen_mask = UI_SCREEN_DEFAULT}

#define UI_BUTTON_AT(id_, text_, x_, y_, w_, h_, on_press_) \
    {.id = (id_),                                           \
     .kind = UI_CTRL_BUTTON,                                \
     .label_text = (text_),                                 \
     .x = (x_),                                             \
     .y = (y_),                                             \
     .width = (w_),                                         \
     .height = (h_),                                        \
     .visible = 1,                                          \
     .screen_mask = UI_SCREEN_DEFAULT,                      \
     .on_press = (on_press_)}

#define UI_FLOATING_BUTTON(id_, text_, x_, y_, w_, h_, on_press_) \
    {.id = (id_),                                                 \
     .kind = UI_CTRL_BUTTON,                                      \
     .label_text = (text_),                                       \
     .x = (x_),                                                   \
     .y = (y_),                                                   \
     .width = (w_),                                               \
     .height = (h_),                                              \
     .visible = 1,                                                \
     .screen_mask = UI_SCREEN_DEFAULT,                            \
     .floating = 1,                                               \
     .on_press = (on_press_)}

#define UI_BUTTON_TOP_AT(id_, text_, x_, y_, w_, h_, on_press_) \
    {.id = (id_),                                               \
     .kind = UI_CTRL_BUTTON,                                    \
     .label_text = (text_),                                     \
     .x = (x_),                                                 \
     .y = (y_),                                                 \
     .width = (w_),                                             \
     .height = (h_),                                            \
     .visible = 1,                                              \
     .screen_mask = UI_SCREEN_TOP,                              \
     .on_press = (on_press_)}

#define UI_FLOATING_BUTTON_TOP(id_, text_, x_, y_, w_, h_, on_press_) \
    {.id = (id_),                                                     \
     .kind = UI_CTRL_BUTTON,                                          \
     .label_text = (text_),                                           \
     .x = (x_),                                                       \
     .y = (y_),                                                       \
     .width = (w_),                                                   \
     .height = (h_),                                                  \
     .visible = 1,                                                    \
     .screen_mask = UI_SCREEN_TOP,                                    \
     .floating = 1,                                                   \
     .on_press = (on_press_)}

#define UI_SLIDER_AT(id_, text_, x_, y_, w_, h_, min_, max_, step_, init_) \
    {.id = (id_),                                                          \
     .kind = UI_CTRL_SLIDER,                                               \
     .label_text = (text_),                                                \
     .x = (x_),                                                            \
     .y = (y_),                                                            \
     .width = (w_),                                                        \
     .height = (h_),                                                       \
     .visible = 1,                                                         \
     .screen_mask = UI_SCREEN_DEFAULT,                                     \
     .min_value = (min_),                                                  \
     .max_value = (max_),                                                  \
     .step = (step_),                                                      \
     .initial_float = (init_)}

#define UI_CYCLE_AT(id_, text_, x_, y_, w_, h_, options_, count_, bound_val_) \
    {.id = (id_),                                                             \
     .kind = UI_CTRL_CYCLE,                                                   \
     .label_text = (text_),                                                   \
     .x = (x_),                                                               \
     .y = (y_),                                                               \
     .width = (w_),                                                           \
     .height = (h_),                                                          \
     .visible = 1,                                                            \
     .screen_mask = UI_SCREEN_DEFAULT,                                        \
     .cycle_options = (options_),                                             \
     .cycle_count = (count_),                                                 \
     .bound_val = (void *)(bound_val_)}

#define UI_TEXT_INPUT_AT(id_, text_, x_, y_, w_, h_, bound_buf_) \
    {.id = (id_),                                                \
     .kind = UI_CTRL_TEXT_INPUT,                                 \
     .label_text = (text_),                                      \
     .x = (x_),                                                  \
     .y = (y_),                                                  \
     .width = (w_),                                              \
     .height = (h_),                                             \
     .visible = 1,                                               \
     .screen_mask = UI_SCREEN_DEFAULT,                           \
     .bound_val = (void *)(bound_buf_)}

#define UI_LABEL_AT(id_, text_, x_, y_, w_, h_) \
    {.id = (id_),                               \
     .kind = UI_CTRL_LABEL,                     \
     .label_text = (text_),                     \
     .x = (x_),                                 \
     .y = (y_),                                 \
     .width = (w_),                             \
     .height = (h_),                            \
     .visible = 1,                              \
     .screen_mask = UI_SCREEN_DEFAULT}

#define UI_BUTTON_COLORED(id_, text_, color_, on_press_) \
    {.id = (id_),                                        \
     .kind = UI_CTRL_BUTTON,                             \
     .label_text = (text_),                              \
     .x = UI_AUTO_COORD,                                 \
     .y = UI_AUTO_COORD,                                 \
     .width = 0,                                         \
     .height = 0,                                        \
     .visible = 1,                                       \
     .screen_mask = UI_SCREEN_DEFAULT,                   \
     .text_color = (color_),                             \
     .on_press = (on_press_)}

#define UI_BUTTON_AT_COLORED(id_, text_, x_, y_, w_, h_, color_, on_press_) \
    {.id = (id_),                                                           \
     .kind = UI_CTRL_BUTTON,                                                \
     .label_text = (text_),                                                 \
     .x = (x_),                                                             \
     .y = (y_),                                                             \
     .width = (w_),                                                         \
     .height = (h_),                                                        \
     .visible = 1,                                                          \
     .screen_mask = UI_SCREEN_DEFAULT,                                      \
     .text_color = (color_),                                                \
     .on_press = (on_press_)}

#define UI_CONTROLS(name_, ...)                                 \
    static const UiControlSpec name_##_specs[] = {__VA_ARGS__}; \
    static UiControlSet name_ = {.specs = name_##_specs, .spec_count = sizeof(name_##_specs) / sizeof(name_##_specs[0])}

#endif
