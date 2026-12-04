#include "world_infinite_ui.h"
#include "world_settings_ui.h"
#include "../components/ui_controls.h"
#include "../components/ui_grid_row.h"
#include "../components/ui_control_metrics.h"
#include "../components/ui_warning_dialog.h"
#include "../../world/make_infinite_progress.h"

enum { MAKE_INFINITE_ID = 0x41A };
constinit static UiControlSet controls{};
constinit static UiWarningDialog *failure{};

static void failure_closed(void *, UiWarningDialogChoice) {
    failure = nullptr;
}

static void make_infinite(void *screen, void *) {
    if (!failure && !make_infinite_progress_open(ui_screen_game(screen), static_cast<const char *>(screen) +
                                                                             SEAM_EditWorldScreen_worldNameOffset)) {
        failure = ui_warning_dialog_open(screen, "numc3ds.worldConversion.failed", "Could not convert the world.",
                                         failure_closed, nullptr);
    }
}

static const UiControlSpec specification = {.id = MAKE_INFINITE_ID,
                                            .kind = UI_CTRL_GRID_BUTTON,
                                            .label_key = "createWorldScreen.action.editLocal",
                                            .label_text = "Make Infinite!",
                                            .height = UI_SETTINGS_BUTTON_HEIGHT,
                                            .visible = 1,
                                            .screen_mask = UI_SCREEN_GRID_ITEM,
                                            .on_press = make_infinite};

void world_infinite_ui_setup(void *screen, int can_expand) {
    ui_controls_destroy(&controls);
    if (!can_expand) {
        return;
    }
    UiWorldSettingsScreenView *view = static_cast<UiWorldSettingsScreenView *>(screen);
    if (!view->option_grid.control) {
        return;
    }
    controls.specs = &specification;
    controls.spec_count = 1;
    if (ui_controls_build(screen, &controls) < 0) {
        return;
    }
    const UiShared *button = ui_controls_shared(&controls, MAKE_INFINITE_ID);
    if (!button || !ui_grid_append_action(screen, view->option_grid.object, &view->row_widths, button)) {
        ui_controls_destroy(&controls);
        return;
    }
    relayout_world_options(screen, view->option_grid.object);
}

int world_infinite_ui_pressed(void *screen, void *event) {
    return controls.screen == screen && ui_controls_dispatch(&controls, event);
}

void world_infinite_ui_closed(void *screen) {
    if (controls.screen == screen) {
        ui_warning_dialog_cancel(failure);
        failure = nullptr;
        ui_controls_destroy(&controls);
    }
}
