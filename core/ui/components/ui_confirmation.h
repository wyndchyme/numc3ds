#ifndef NUMC3DS_UI_CONFIRMATION_H
#define NUMC3DS_UI_CONFIRMATION_H

struct UiConfirmation;
enum UiConfirmationChoice { UI_CONFIRM_CANCEL = -1, UI_CONFIRM_NO, UI_CONFIRM_YES };
using UiConfirmationComplete = void (*)(void *context, UiConfirmationChoice choice);

UiConfirmation *ui_confirmation_open(void *owner, const char *title_key, const char *message_key, const char *yes_key,
                                     const char *no_key, UiConfirmationComplete complete, void *context);
/* completes with CANCEL after the native screen closes */
void ui_confirmation_cancel(UiConfirmation *prompt);
#endif
