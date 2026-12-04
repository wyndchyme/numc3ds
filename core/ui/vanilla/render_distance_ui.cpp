#include "ui/framework/ui_types.h"
#include "render_distance_ui.h"
#include "ui_slider.h"
#include "ui_option_row.h"
#include "ui_runtime.h"
#include "ui_warning_dialog.h"
#include "ui_localize.h"
#include "ui_seam_bridge.h"
#include "ui_layout_math.h"
#include "settings/render_distance.h"

constinit static void *owner{}, *options{}, *slider{}, *row{};
constinit static UiWarningDialog *warning{};
constinit static int pending{};

static void confirmed(void *context, UiWarningDialogChoice choice) {
    warning = nullptr;
    if (context != owner || !owner) {
        return;
    }
    if (choice == UI_WARNING_YES) {
        render_distance_acknowledge_warning(options);
        render_distance_set(options, pending);
    }
    ui_stepped_slider_set_value(slider, render_distance_get(options));
}

static void changed(void *screen, float value, void *) {
    if (screen != owner || !options) {
        return;
    }
    int chunks = static_cast<int>(value);
    if (chunks == render_distance_get(options)) {
        return;
    }
    if (chunks > render_distance_get(options) && chunks > render_distance_default() &&
        !render_distance_warning_acknowledged()) {
        pending = chunks;
        ui_stepped_slider_set_value(slider, render_distance_get(options));
        if (!warning) {
            warning = ui_warning_dialog_open(owner, "options.renderDistance.performanceWarning",
                                             "Game performance is not guaranteed at this render distance. Continue?",
                                             confirmed, owner);
        }
        return;
    }
    render_distance_set(options, chunks);
    ui_stepped_slider_set_value(slider, render_distance_get(options));
}

void render_distance_ui_destroy(void *screen) {
    if (screen != owner) {
        return;
    }
    owner = options = slider = row = nullptr;
    if (warning) {
        ui_warning_dialog_cancel(warning);
    }
    warning = nullptr;
}

int render_distance_ui_build(void *screen, UiSharedVector *graphics) {
    render_distance_ui_destroy(owner);
    UiShared control = {};
    UiShared built = {};
    int values[64];
    int count = render_distance_maximum() - render_distance_minimum() + 1;
    if (!screen || !graphics || count < 2 || count > 64) {
        return 0;
    }
    options = (reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions))(ui_screen_game(screen));
    if (!options) {
        return 0;
    }
    for (int i = 0; i < count; i++) {
        values[i] = render_distance_minimum() + i;
    }
    if (!ui_stepped_slider_create_shared(screen, values, static_cast<unsigned>(count), render_distance_get(options),
                                         changed, nullptr, &control)) {
        return 0;
    }
    if (!ui_option_row_create_bound_shared(&control, reinterpret_cast<const void *>(SEAM_Options_renderDistance),
                                           &built)) {
        ui_shared_release(&control);
        return 0;
    }
    (reinterpret_cast<void (*)(void *, UiShared *)>(SEAM_OptionsVector_push))(graphics, &built);
    owner = screen;
    slider = control.object;
    row = built.object;
    ui_shared_release(&built);
    ui_shared_release(&control);
    render_distance_ui_update(screen);
    return 1;
}

void render_distance_ui_update(void *screen) {
    if (screen != owner || !options || !slider) {
        return;
    }
    int holding = (static_cast<UiSliderView *>(slider))->dragging != 0;
    if (!holding) {
        ui_stepped_slider_set_value(slider, render_distance_get(options));
    }
}

int render_distance_ui_label(void *object, char *out, unsigned capacity) {
    if (!row || object != row || !options || !slider) {
        return 0;
    }
    int chunks = (static_cast<UiSliderView *>(slider))->dragging ? ui_stepped_slider_get_value(slider)
                                                                 : render_distance_get(options);
    char number[16], distance[80], title[80];
    unsigned length = 0;
    number[0] = 0;
    append_int(number, sizeof(number), &length, chunks);
    const char *value_arguments[] = {number};
    ui_localized_format(distance, sizeof(distance), "options.renderDistanceFormat", "%s chunks", value_arguments, 1);
    ui_localized_label(title, sizeof(title), "options.renderDistance", "Render Distance");
    const char *label_arguments[] = {title, distance};
    ui_localized_format(out, capacity, "options.sliderLabelFormat", "%s: %s", label_arguments, 2);
    return 1;
}
