#include "world_transfer_ui.h"
#include "world_transfer_service.h"
#include "../ui/components/ui_grid_row.h"
#include "../ui/components/ui_control_metrics.h"
#include "../ui/framework/ui_localize.h"
#include "../ui/components/ui_widgets.h"
#include "../ui/vanilla/world_settings_ui.h"

static void export_pressed(void *screen, void *) {
    world_transfer_request_export(screen);
}

static UiControlSpec wt_edit_control_specs[] = {{.id = WORLD_TRANSFER_EXPORT_ID,
                                                 .kind = UI_CTRL_GRID_BUTTON,
                                                 .label_key = "numc3ds.transfer.export_action",
                                                 .label_text = "Export World",
                                                 .height = UI_SETTINGS_BUTTON_HEIGHT,
                                                 .visible = 1,
                                                 .screen_mask = UI_SCREEN_GRID_ITEM,
                                                 .on_press = export_pressed}};

void wt_ui_reset(WtTransferUi *ui) {
    if (ui) {
        if (ui->export_prompt) {
            ui_warning_dialog_cancel(ui->export_prompt);
        }
        ui->export_prompt = nullptr;
        ui_controls_destroy(&ui->edit_controls);
    }
}

void *wt_ui_export_button(WtTransferUi *ui) {
    return ui ? ui_controls_find(&ui->edit_controls, WORLD_TRANSFER_EXPORT_ID) : nullptr;
}

void wt_ui_set_export_label(WtTransferUi *ui, int replace) {
    char label[96];
    void *button = wt_ui_export_button(ui);
    if (!button) {
        return;
    }
    const char *key = replace ? "numc3ds.transfer.replace" : "numc3ds.transfer.export_action";
    const char *fallback = replace ? "Replace Export" : "Export World";
    ui_localized_label(label, sizeof(label), key, fallback);
    ui_button_set_label(button, label);
}

static const char *wt_edit_world_text(void *screen, u32 offset) {
    return screen ? reinterpret_cast<const char *>(static_cast<u8 *>(screen) + offset) : "";
}

const char *wt_ui_world_id(void *screen) {
    return wt_edit_world_text(screen, SEAM_EditWorldScreen_worldNameOffset);
}

const char *wt_ui_world_display_name(void *screen) {
    return wt_edit_world_text(screen, SEAM_EditWorldScreen_displayNameOffset);
}

int wt_ui_confirm_export(WtTransferUi *ui, void *screen, int replace, UiWarningDialogComplete complete) {
    static const UiWarningDialogLabels export_labels = {"numc3ds.transfer.export_action", "Export World", "gui.cancel",
                                                        "Cancel"};
    static const UiWarningDialogLabels replace_labels = {"numc3ds.transfer.replace", "Replace Export", "gui.cancel",
                                                         "Cancel"};
    if (!ui || ui->export_prompt || !screen || !complete) {
        return 0;
    }
    char message[1024];
    const char *arguments[] = {wt_ui_world_display_name(screen)};
    ui_localized_format(
        message, sizeof(message), replace ? "numc3ds.transfer.replace_confirm" : "numc3ds.transfer.export_confirm",
        replace ? "An export of \"%s\" already exists. Replace it?" : "Export a copy of \"%s\" to the SD card?",
        arguments, 1);
    ui->export_replace = replace;
    ui->export_prompt = ui_warning_dialog_open_labeled(screen, nullptr, message,
                                                       replace ? &replace_labels : &export_labels, complete, screen);
    return ui->export_prompt != nullptr;
}

void wt_ui_edit_setup(WtTransferUi *ui, void *screen) {
    UiElementView *name_field = nullptr;
    UiElementView *name_title = nullptr;

    if (!ui || !screen) {
        return;
    }
    ui_controls_destroy(&ui->edit_controls);
    ui->edit_controls.specs = wt_edit_control_specs;
    ui->edit_controls.spec_count = sizeof(wt_edit_control_specs) / sizeof(wt_edit_control_specs[0]);
    UiWorldSettingsScreenView *view = static_cast<UiWorldSettingsScreenView *>(screen);
    void *grid = view->option_grid.control ? view->option_grid.object : nullptr;
    if (!grid) {
        return;
    }
    UiSharedVector *children = &static_cast<UiContainerView *>(grid)->children;
    unsigned count = children->begin ? static_cast<unsigned>(children->end - children->begin) : 0;
    unsigned index = 0;
    for (const int *row = view->row_widths.begin; row && row < view->row_widths.end; row++) {
        if (*row <= 0 || static_cast<unsigned>(*row) > count - index) {
            return;
        }
        if (*row == 2) {
            name_title = static_cast<UiElementView *>(children->begin[index].object);
            name_field = static_cast<UiElementView *>(children->begin[index + 1].object);
            break;
        }
        index += static_cast<unsigned>(*row);
    }
    if (!name_title || !name_field) {
        return;
    }
    wt_edit_control_specs[0].width = name_field->width;
    if (ui_controls_build(screen, &ui->edit_controls) < 0) {
        return;
    }
    const UiShared *button = ui_controls_shared(&ui->edit_controls, WORLD_TRANSFER_EXPORT_ID);
    if (!button || !button->object || !button->control) {
        return;
    }
    if (!ui_grid_append_action(screen, grid, &view->row_widths, button)) {
        return;
    }
    relayout_world_options(screen, grid);
}

using WtTaskConstructor = void *(*)(void *, void *, int, void *);
using WtPushProgress = void (*)(void *, const u32 *, const u32 *, void **);
int wt_ui_push_progress(void *chooser, int operation_kind, const char *message_text) {
    u32 operation = 0;
    u32 message = 0;
    u32 operation_scratch = 0;
    u32 message_scratch = 0;
    GameAllocWithSelector alloc = reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector);
    if (!chooser) {
        return 0;
    }
    void *game = *static_cast<void **>(chooser);
    void *task = alloc(0x14, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!task) {
        return 0;
    }
    reinterpret_cast<WtTaskConstructor>(SEAM_ProgressScreenTask_constructor)(task, game, 1, nullptr);
    void *slot = task;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(
        &operation, operation_kind == WT_JOURNAL_IMPORT ? "numc3ds.transfer.import" : "numc3ds.transfer.export",
        &operation_scratch);
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&message, message_text, &message_scratch);
    /* the screen constructor takes references to native string objects */
    reinterpret_cast<WtPushProgress>(SEAM_ScreenChooser_pushProgressScreen)(chooser, &operation, &message, &slot);
    drop_str(&operation);
    drop_str(&message);
    if (slot) {
        release_obj(slot);
    }
    return 1;
}
