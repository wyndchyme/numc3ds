#ifndef NUMC3DS_TEXT_ENTRY_SESSION_H
#define NUMC3DS_TEXT_ENTRY_SESSION_H

using UiTextEntryComplete = void (*)(void *context, const char *text, int accepted);
/* Transform editable UTF-8 text and its byte cursor, initial is set once per entry */
using UiTextEntryFilter = int (*)(void *context, char *text, unsigned capacity, unsigned *cursor, int initial);
int ui_text_entry_open_filtered(void *owner, const char *initial, unsigned limit, unsigned keyboard_flags,
                                UiTextEntryComplete complete, void *context, UiTextEntryFilter filter,
                                void *filter_context, const char *title = "advMode.command");
int ui_text_entry_open(void *owner, const char *initial, unsigned limit, unsigned keyboard_flags,
                       UiTextEntryComplete complete, void *context, const char *title = "advMode.command");
int ui_text_entry_active();
void ui_text_entry_finish(int accepted);
void ui_text_entry_cancel_owner(void *owner);
int ui_text_entry_owner_pending(void *owner);

const char *ui_text_entry_title();
#endif
