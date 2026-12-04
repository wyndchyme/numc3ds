#ifndef NUMC3DS_UI_WARNING_DIALOG_H
#define NUMC3DS_UI_WARNING_DIALOG_H

struct UiWarningDialog;
enum UiWarningDialogChoice { UI_WARNING_CANCEL = -1, UI_WARNING_NO, UI_WARNING_YES };
using UiWarningDialogComplete = void (*)(void *context, UiWarningDialogChoice choice);

struct UiWarningDialogLabels {
    const char *accept_key, *accept_text, *cancel_key, *cancel_text;
};

/* opens the stock framed AchievementWarningScreen with a caller-supplied message */
UiWarningDialog *ui_warning_dialog_open(void *owner, const char *message_key, const char *message_fallback,
                                        UiWarningDialogComplete complete, void *context);
UiWarningDialog *ui_warning_dialog_open_ok(void *owner, const char *message_key, const char *message_fallback,
                                           UiWarningDialogComplete complete, void *context);
UiWarningDialog *ui_warning_dialog_open_labeled(void *owner, const char *message_key, const char *message_fallback,
                                                const UiWarningDialogLabels *labels, UiWarningDialogComplete complete,
                                                void *context);
/* completes with CANCEL after the native screen closes */
void ui_warning_dialog_cancel(UiWarningDialog *dialog);

#endif
