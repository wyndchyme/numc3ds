#ifndef NUMC3DS_WORLD_TRANSFER_UI_H
#define NUMC3DS_WORLD_TRANSFER_UI_H

#include "../ui/components/ui_controls.h"
#include "../ui/components/ui_warning_dialog.h"

struct WtTransferUi {
    UiControlSet edit_controls;
    UiWarningDialog *export_prompt;
    int export_replace;
};

void wt_ui_reset(WtTransferUi *ui);
void wt_ui_edit_setup(WtTransferUi *ui, void *screen);
void *wt_ui_export_button(WtTransferUi *ui);
void wt_ui_set_export_label(WtTransferUi *ui, int replace);
const char *wt_ui_world_id(void *screen);
const char *wt_ui_world_display_name(void *screen);
int wt_ui_confirm_export(WtTransferUi *ui, void *screen, int replace, UiWarningDialogComplete complete);
int wt_ui_push_progress(void *chooser, int operation_kind, const char *message_text);

#endif
