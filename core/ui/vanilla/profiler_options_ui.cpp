#include "profiler_options_ui.h"
#include "options_registry.h"
#include "../components/ui_option_row.h"
#include "../components/ui_slider.h"
#include "../framework/ui_localize.h"
#include "../../settings/profiler_settings.h"

enum { MAX_CHOICES = 4 };

struct ProfilerSlider {
    ProfilerSetting setting;
    const char *key;
    const char *label;
    const char *const *names;
    const char *suffix;
    void *slider;
};

static const char *const overlay_names[] = {"Off", "FPS", "Full"};
static const char *const corner_names[] = {"Top left", "Top right", "Bottom left", "Bottom right"};

static ProfilerSlider sliders[] = {
    {PROFILER_OVERLAY, "options.numc3ds.profilerOverlay", "Overlay", overlay_names, nullptr, nullptr},
    {PROFILER_CORNER, "options.numc3ds.profilerCorner", "Overlay corner", corner_names, nullptr, nullptr},
    {PROFILER_SCALE, "options.numc3ds.profilerScale", "Overlay scale", nullptr, "%", nullptr},
    {PROFILER_OPACITY, "options.numc3ds.profilerOpacity", "Background opacity", nullptr, "%", nullptr},
};

constinit static void *owner{};

/* choice settings use stepped stops, Numeric settings use the continuous slider and round its position to the
   setting's step */
static int position_value(const ProfilerSlider *slider, float position) {
    int minimum = profiler_settings_minimum(slider->setting);
    int step = profiler_settings_step(slider->setting);
    int steps = (profiler_settings_maximum(slider->setting) - minimum) / step;
    return minimum + static_cast<int>(position * static_cast<float>(steps) + 0.5f) * step;
}

static float value_position(const ProfilerSlider *slider, int value) {
    int minimum = profiler_settings_minimum(slider->setting);
    return static_cast<float>(value - minimum) /
           static_cast<float>(profiler_settings_maximum(slider->setting) - minimum);
}

static int slider_value(const ProfilerSlider *slider) {
    if (!slider->slider) {
        return profiler_settings_get(slider->setting);
    }
    return slider->names ? ui_stepped_slider_get_value(slider->slider)
                         : position_value(slider, ui_continuous_slider_get_position(slider->slider));
}

static void slider_changed(void *screen, float value, void *context) {
    ProfilerSlider *slider = static_cast<ProfilerSlider *>(context);
    if (screen == owner) {
        profiler_settings_set(slider->setting, slider->names ? static_cast<int>(value) : position_value(slider, value));
    }
}

static void slider_caption(void *context, char *text, unsigned capacity) {
    ProfilerSlider *slider = static_cast<ProfilerSlider *>(context);
    int value = slider_value(slider);
    char display[32];
    unsigned length = 0;
    display[0] = 0;
    if (slider->names) {
        int index = value - profiler_settings_minimum(slider->setting);
        static constexpr const char *overlay_keys[] = {"numc3ds.profiler.off", "numc3ds.profiler.fps",
                                                        "numc3ds.profiler.full"};
        static constexpr const char *corner_keys[] = {"numc3ds.profiler.topLeft", "numc3ds.profiler.topRight",
                                                       "numc3ds.profiler.bottomLeft", "numc3ds.profiler.bottomRight"};
        const char *const *keys = slider->setting == PROFILER_OVERLAY ? overlay_keys : corner_keys;
        int choice = index < 0 ? 0 : index;
        ui_localized_label(display, sizeof(display), keys[choice], slider->names[choice]);
    } else {
        append_int(display, sizeof(display), &length, value);
        append(display, sizeof(display), &length, slider->suffix);
    }
    char label[48];
    ui_localized_label(label, sizeof(label), slider->key, slider->label);
    const char *arguments[] = {label, display};
    ui_localized_format(text, capacity, "options.sliderLabelFormat", "%s: %s", arguments, 2);
}

static int create_stepped(void *screen, ProfilerSlider *slider, UiShared *control) {
    int minimum = profiler_settings_minimum(slider->setting);
    int step = profiler_settings_step(slider->setting);
    unsigned count = static_cast<unsigned>((profiler_settings_maximum(slider->setting) - minimum) / step + 1);
    int values[MAX_CHOICES];
    if (count > MAX_CHOICES) {
        return 0;
    }
    for (unsigned index = 0; index < count; index++) {
        values[index] = minimum + static_cast<int>(index) * step;
    }
    return ui_stepped_slider_create_shared(screen, values, count, profiler_settings_get(slider->setting),
                                           slider_changed, slider, control);
}

static int append_slider(void *screen, UiSharedVector *rows, ProfilerSlider *slider) {
    UiShared control = {};
    UiShared row = {};
    int created = slider->names ? create_stepped(screen, slider, &control)
                                : ui_continuous_slider_create_shared(
                                      screen, value_position(slider, profiler_settings_get(slider->setting)),
                                      slider_changed, slider, &control);
    if (!created) {
        return 0;
    }
    /* a label key selects the option row type that accepts a caption formatter */
    int built = ui_option_row_create_shared(&control, slider->key, slider->label, nullptr, &row);
    if (built) {
        built = ui_option_row_set_formatter(row.object, slider_caption, slider);
    }
    if (built) {
        (reinterpret_cast<void (*)(void *, const UiShared *)>(SEAM_OptionsVector_push))(rows, &row);
        slider->slider = control.object;
    }
    ui_shared_release(&row);
    ui_shared_release(&control);
    return built;
}

int profiler_options_ui_append_rows(void *screen, UiSharedVector *rows) {
    owner = screen;
    for (unsigned index = 0; index < sizeof(sliders) / sizeof(sliders[0]); index++) {
        if (!append_slider(screen, rows, &sliders[index])) {
            return 0;
        }
    }
    return 1;
}

void profiler_options_ui_destroy() {
    for (unsigned index = 0; index < sizeof(sliders) / sizeof(sliders[0]); index++) {
        sliders[index].slider = nullptr;
    }
    owner = nullptr;
}

int profiler_options_ui_frame_graph_enabled() {
    return profiler_settings_get(PROFILER_FRAME_GRAPH);
}

void profiler_options_ui_set_frame_graph(int enabled) {
    profiler_settings_set(PROFILER_FRAME_GRAPH, enabled ? 1 : 0);
}
