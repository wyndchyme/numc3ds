#include "old3ds_camera_options.h"
#include "options_registry.h"
#include "ui_dropdown.h"
#include "ui_option_row.h"
#include "ui_runtime.h"
#include "ui_localize.h"
#include "../../settings/old3ds_camera_settings.h"
#include "../../util/console_model.h"
#include "internal.h"

enum {
    MODE_ID = 12200,
    FIRST_SETTING_ID = 12201,
    RESET_ID = 12220,
};

static const CameraSetting setting_rows[] = {
    CAMERA_SETTING_LOOK_X,       CAMERA_SETTING_LOOK_Y,          CAMERA_SETTING_CURVE,
    CAMERA_SETTING_ACCELERATION, CAMERA_SETTING_MODIFIER_TOGGLE,
};

enum { SETTING_ROW_COUNT = sizeof(setting_rows) / sizeof(setting_rows[0]) };
static_assert(OLD3DS_CAMERA_OPTION_CAPACITY == SETTING_ROW_COUNT + 2, "Camera option row count");

static const char *const mode_labels[CAMERA_MODE_COUNT] = {"L + Circle Pad", "Circle Pad Pro", "Touchpad",
                                                           "ABXY camera"};
static const char *const curve_labels[CAMERA_CURVE_COUNT] = {"Linear", "Precision", "Quick"};

static void changed_mode(void *listener, int id);
static void toggled_mode(void *listener, void *control, int expanded);

static void *dropdown_vtable[] = {nullptr, nullptr, reinterpret_cast<void *>(changed_mode),
                                  reinterpret_cast<void *>(toggled_mode)};
static UiDropdownListener dropdown_listener = {dropdown_vtable};
static char localized_modes[CAMERA_MODE_COUNT][32];
static const char *const mode_choices[] = {localized_modes[0], localized_modes[1], localized_modes[2],
                                           localized_modes[3]};
static const UiDropdownOptions dropdown_options = {mode_choices, CAMERA_MODE_COUNT, &dropdown_listener};
constinit static UiControlSet *active_controls{};

static void describe_setting(CameraSetting setting, char *text, unsigned capacity) {
    unsigned length = 0;
    int value = old3ds_camera_setting(setting);
    static constexpr const char *setting_keys[CAMERA_SETTING_COUNT] = {
        "numc3ds.camera.horizontalGain", "numc3ds.camera.verticalGain",      "numc3ds.camera.modifier",
        "numc3ds.camera.response",       "numc3ds.camera.outerAcceleration",
    };
    char label[64];
    ui_localized_label(label, sizeof(label), setting_keys[setting], old3ds_camera_setting_name(setting));
    text[0] = 0;
    append(text, capacity, &length, label);
    append(text, capacity, &length, ": ");
    if (setting == CAMERA_SETTING_MODIFIER_TOGGLE) {
        ui_localized_label(label, sizeof(label), value ? "numc3ds.camera.toggle" : "numc3ds.camera.hold",
                           value ? "Toggle" : "Hold");
        append(text, capacity, &length, label);
    } else if (setting == CAMERA_SETTING_CURVE) {
        static constexpr const char *curve_keys[] = {"numc3ds.camera.linear", "numc3ds.camera.precision",
                                                     "numc3ds.camera.quick"};
        ui_localized_label(label, sizeof(label), curve_keys[value], curve_labels[value]);
        append(text, capacity, &length, label);
    } else {
        append_int(text, capacity, &length, value);
        if (setting == CAMERA_SETTING_LOOK_X || setting == CAMERA_SETTING_LOOK_Y ||
            setting == CAMERA_SETTING_ACCELERATION) {
            append(text, capacity, &length, "%");
        }
    }
}

void old3ds_camera_options_refresh(UiControlSet *controls) {
    char label[64];
    ui_dropdown_set_value(ui_controls_find(controls, MODE_ID), old3ds_camera_mode());
    for (unsigned row = 0; row < SETTING_ROW_COUNT; row++) {
        void *button = ui_controls_find(controls, FIRST_SETTING_ID + static_cast<int>(row));
        if (button) {
            describe_setting(setting_rows[row], label, sizeof(label));
            ui_button_set_label(button, label);
        }
    }
}

static void changed_mode(void *, int id) {
    if (id != MODE_ID || !active_controls) {
        return;
    }
    int value = ui_dropdown_value(ui_controls_find(active_controls, MODE_ID));
    if (value >= 0 && value < CAMERA_MODE_COUNT) {
        old3ds_camera_set_mode(static_cast<CameraMode>(value));
        old3ds_camera_options_refresh(active_controls);
    }
}

static void toggled_mode(void *, void *, int) {
}

static void press_setting(void *, void *button) {
    int row = ui_button_id(button) - FIRST_SETTING_ID;
    if (row >= 0 && row < static_cast<int>(SETTING_ROW_COUNT)) {
        old3ds_camera_cycle_setting(setting_rows[row]);
    }
    old3ds_camera_options_refresh(active_controls);
}

static void press_reset(void *, void *) {
    old3ds_camera_reset_mode();
    old3ds_camera_options_refresh(active_controls);
}

unsigned old3ds_camera_options_count() {
    return console_is_old3ds() ? OLD3DS_CAMERA_OPTION_CAPACITY : 0;
}

void old3ds_camera_options_describe(UiControlSpec *specs, int width, int height) {
    static constexpr const char *mode_keys[] = {"numc3ds.camera.circlePad", "numc3ds.camera.circlePadPro",
                                                "numc3ds.camera.touchpad", "numc3ds.camera.abxy"};
    for (unsigned i = 0; i < CAMERA_MODE_COUNT; i++) {
        ui_localized_label(localized_modes[i], sizeof(localized_modes[i]), mode_keys[i], mode_labels[i]);
    }
    specs[0] = UiControlSpec{.id = MODE_ID,
                             .kind = UI_CTRL_DROPDOWN,
                             .label_text = "Camera mode",
                             .width = width,
                             .height = height,
                             .visible = 1,
                             .native_seam = &dropdown_options};
    for (unsigned row = 0; row < SETTING_ROW_COUNT; row++) {
        specs[1 + row] = UiControlSpec{.id = FIRST_SETTING_ID + static_cast<int>(row),
                                       .kind = UI_CTRL_GRID_BUTTON,
                                       .label_text = old3ds_camera_setting_name(setting_rows[row]),
                                       .width = width,
                                       .height = height,
                                       .visible = 1,
                                       .on_press = press_setting};
    }
    specs[1 + SETTING_ROW_COUNT] = UiControlSpec{.id = RESET_ID,
                                                 .kind = UI_CTRL_GRID_BUTTON,
                                                 .label_key = "numc3ds.camera.reset",
                                                 .label_text = "Reset camera settings",
                                                 .width = width,
                                                 .height = height,
                                                 .visible = 1,
                                                 .on_press = press_reset};
}

int old3ds_camera_options_append(UiControlSet *controls, UiSharedVector *input) {
    void *row = nullptr;
    active_controls = controls;
    if (!options_append_control_row(controls, input, MODE_ID, "numc3ds.camera.mode", "Camera mode", &row)) {
        return 0;
    }
    ui_option_row_set_section(row, "numc3ds.camera.section", "Old 3DS Camera");
    for (unsigned index = 0; index < SETTING_ROW_COUNT; index++) {
        if (!options_append_unlabeled_control_row(controls, input, FIRST_SETTING_ID + static_cast<int>(index),
                                                  nullptr)) {
            return 0;
        }
    }
    return options_append_unlabeled_control_row(controls, input, RESET_ID, nullptr);
}
