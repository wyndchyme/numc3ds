#include "ui_heap.h"
#include "ui_warning_dialog.h"
#include "ui_runtime.h"
#include "ui_localize.h"
#include "ui_native_vtable.h"
#include "ui_screen_vtables.h"
#include "ui_widgets.h"
#include "ui_seam_bridge.h"
#include "ui_controller_tips.h"
#include "ui_controls.h"
#include "state.h"

enum {
    WARNING_SCREEN_BYTES = 0xAC,
    WARNING_VTABLE_BYTES = 0x1A0,
    WARNING_OWNER_VTABLE_BYTES = 0x98,
    WARNING_OWNER_PRESSED_SLOT = 2,
};

struct UiWarningDialog {
    UiWarningDialog *next;
    UiShared screen;
    UiNativeVtable vtable;
    UiNativeVtable owner_vtable;
    UiWarningDialogComplete complete;
    void *context;
    UiWarningDialogChoice choice;
    int back_requested;
    int closing;
    bool single_button;
    char accept_label[96], cancel_label[96];
};

constinit static UiWarningDialog *dialogs{};

static UiWarningDialog *find_dialog(void *screen) {
    for (UiWarningDialog *dialog = dialogs; dialog; dialog = dialog->next) {
        if (dialog->screen.object == screen) {
            return dialog;
        }
    }
    return nullptr;
}

static void on_setup(void *screen) {
    UiWarningDialog *dialog = find_dialog(screen);
    if (!dialog) {
        return;
    }
    const void *const *original = static_cast<const void *const *>(dialog->vtable.source_entries);
    (reinterpret_cast<void (*)(void *)>(original[SCREEN_VTBL_SETUP]))(screen);
    UiSharedVector *buttons = &(static_cast<UiScreenView *>(screen))->buttons;
    void *cancel_button = nullptr;
    for (UiShared *entry = buttons->begin; entry && entry < buttons->end; entry++) {
        int id = ui_button_id(entry->object);
        const char *label = "";
        if (id == 0) {
            label = dialog->accept_label;
            if (dialog->single_button) {
                auto &element = static_cast<UiButtonView *>(entry->object)->element;
                element.x = (UI_SCREEN_BOTTOM_WIDTH - element.width) / 2;
                element.selected = true;
            }
        } else if (id == 1) {
            label = dialog->cancel_label;
            cancel_button = entry->object;
        }
        if (*label) {
            ui_button_set_label(entry->object, label);
        }
    }
    if (dialog->single_button && cancel_button) {
        ui_screen_remove_button(screen, cancel_button);
    }
}

static void on_render(void *screen, int x, int y, int mask, float tick) {
    UiWarningDialog *dialog = find_dialog(screen);
    if (!dialog) {
        return;
    }
    if (mask & UI_SCREEN_TOP) {
        ui_controller_tips_render_standard(screen, 1, 0);
    }
    const void *const *original = static_cast<const void *const *>(dialog->vtable.source_entries);
    (reinterpret_cast<void (*)(void *, int, int, int, float)>(original[SCREEN_VTBL_RENDER]))(screen, x, y, mask, tick);
}

static void on_pressed(void *screen, void *button) {
    UiWarningDialog *dialog = find_dialog(screen);
    if (!dialog || dialog->closing) {
        return;
    }
    int id = ui_button_id(button);
    if (id != 0 && id != 1) {
        return;
    }
    ui_play_button_sound(screen);
    dialog->choice = id == 0 ? UI_WARNING_YES : UI_WARNING_NO;
    dialog->closing = 1;
    ui_screen_close(screen);
}

static void on_owner_pressed(void *owner, void *button) {
    on_pressed(static_cast<u8 *>(owner) - SCREEN_BUTTON_OWNER_OFFSET, button);
}

static int on_back(void *screen, int reason) {
    UiWarningDialog *dialog = find_dialog(screen);
    const void *const *original;
    if (!dialog) {
        return 0;
    }
    if (dialog->closing) {
        return 1;
    }
    if (reason == 0) {
        ui_play_button_sound(screen);
        dialog->back_requested = 1;
        dialog->choice = UI_WARNING_CANCEL;
    }
    dialog->closing = 1;
    original = static_cast<const void *const *>(dialog->vtable.source_entries);
    return (reinterpret_cast<int (*)(void *, int)>(original[SCREEN_VTBL_ON_BACK]))(screen, reason);
}

static void on_closed(void *screen) {
    UiWarningDialog *dialog = find_dialog(screen);
    const void *const *original;
    if (!dialog) {
        return;
    }
    UiWarningDialogComplete complete;
    complete = dialog->complete;
    UiWarningDialogChoice choice;
    choice = dialog->back_requested ? UI_WARNING_CANCEL : dialog->choice;
    void *context;
    context = dialog->context;
    dialog->complete = nullptr;
    original = static_cast<const void *const *>(dialog->vtable.source_entries);
    for (UiWarningDialog **entry = &dialogs; *entry; entry = &(*entry)->next) {
        if (*entry == dialog) {
            *entry = dialog->next;
            break;
        }
    }
    *static_cast<const void **>(screen) = dialog->vtable.source_entries;
    *reinterpret_cast<const void **>(static_cast<u8 *>(screen) + SCREEN_BUTTON_OWNER_OFFSET) =
        dialog->owner_vtable.source_entries;
    (reinterpret_cast<void (*)(void *)>(original[SCREEN_VTBL_CLOSED]))(screen);
    ui_shared_release(&dialog->screen);
    ui_native_vtable_destroy(&dialog->vtable);
    ui_native_vtable_destroy(&dialog->owner_vtable);
    ui_heap_free(dialog);
    if (complete) {
        complete(context, choice);
    }
}

static UiWarningDialog *open(void *owner, const char *message_key, const char *message_fallback,
                             const UiWarningDialogLabels *labels, UiWarningDialogComplete complete,
                             void *context, bool single_button) {
    void *game = ui_screen_game(owner);
    void *client = ui_screen_client(owner);
    char message[1024];
    if (!game || !client || !complete) {
        return nullptr;
    }
    UiWarningDialog *dialog;
    dialog = static_cast<UiWarningDialog *>(ui_heap_alloc(sizeof(*dialog)));
    if (!dialog) {
        return nullptr;
    }
    zero(dialog, sizeof(*dialog));
    dialog->complete = complete;
    dialog->context = context;
    dialog->choice = UI_WARNING_CANCEL;
    dialog->single_button = single_button;
    if (labels) {
        ui_localized_label(dialog->accept_label, sizeof(dialog->accept_label), labels->accept_key, labels->accept_text);
        ui_localized_label(dialog->cancel_label, sizeof(dialog->cancel_label), labels->cancel_key, labels->cancel_text);
    }
    ui_localized_label(message, sizeof(message), message_key, message_fallback);
    void *memory = ui_seam_heap_alloc(WARNING_SCREEN_BYTES);
    void *screen = memory ? (reinterpret_cast<WarningScreenCtor>(SEAM_AchievementWarningScreen_ctor))(memory, game,
                                                                                                      client, 0, 0, 0)
                          : nullptr;
    if (!screen) {
        ui_heap_free(dialog);
        return nullptr;
    }
    ui_warning_set_message(screen, message);
    if (!ui_shared_from_object(screen, &dialog->screen)) {
        ui_heap_free(dialog);
        return nullptr;
    }
    if (!ui_native_vtable_clone(&dialog->vtable, *static_cast<void **>(screen), WARNING_VTABLE_BYTES, 8) ||
        !ui_native_vtable_clone(&dialog->owner_vtable,
                                *reinterpret_cast<void **>(static_cast<u8 *>(screen) + SCREEN_BUTTON_OWNER_OFFSET),
                                WARNING_OWNER_VTABLE_BYTES, 8) ||
        !ui_native_vtable_patch(&dialog->owner_vtable, WARNING_OWNER_PRESSED_SLOT,
                                reinterpret_cast<void *>(on_owner_pressed), nullptr) ||
        !ui_native_vtable_patch(&dialog->vtable, SCREEN_VTBL_BUTTON_PRESSED, reinterpret_cast<void *>(on_pressed),
                                nullptr) ||
        !ui_native_vtable_patch(&dialog->vtable, SCREEN_VTBL_SETUP, reinterpret_cast<void *>(on_setup), nullptr) ||
        !ui_native_vtable_patch(&dialog->vtable, SCREEN_VTBL_RENDER, reinterpret_cast<void *>(on_render), nullptr) ||
        !ui_native_vtable_patch(&dialog->vtable, SCREEN_VTBL_ON_BACK, reinterpret_cast<void *>(on_back), nullptr) ||
        !ui_native_vtable_patch(&dialog->vtable, SCREEN_VTBL_CLOSED, reinterpret_cast<void *>(on_closed), nullptr)) {
        ui_shared_release(&dialog->screen);
        ui_native_vtable_destroy(&dialog->vtable);
        ui_native_vtable_destroy(&dialog->owner_vtable);
        ui_heap_free(dialog);
        return nullptr;
    }
    dialog->next = dialogs;
    dialogs = dialog;
    ui_native_vtable_apply(screen, 0, &dialog->vtable);
    ui_native_vtable_apply(screen, SCREEN_BUTTON_OWNER_OFFSET, &dialog->owner_vtable);
    (reinterpret_cast<void (*)(void *, UiShared *, int)>(SEAM_MinecraftGame_pushScreen))(game, &dialog->screen, 0);
    return dialog;
}

UiWarningDialog *ui_warning_dialog_open_labeled(void *owner, const char *message_key, const char *message_fallback,
                                                const UiWarningDialogLabels *labels, UiWarningDialogComplete complete,
                                                void *context) {
    return open(owner, message_key, message_fallback, labels, complete, context, false);
}

UiWarningDialog *ui_warning_dialog_open_ok(void *owner, const char *message_key, const char *message_fallback,
                                           UiWarningDialogComplete complete, void *context) {
    constexpr UiWarningDialogLabels labels{"gui.ok", "OK", nullptr, nullptr};
    return open(owner, message_key, message_fallback, &labels, complete, context, true);
}

UiWarningDialog *ui_warning_dialog_open(void *owner, const char *message_key, const char *message_fallback,
                                        UiWarningDialogComplete complete, void *context) {
    return ui_warning_dialog_open_labeled(owner, message_key, message_fallback, nullptr, complete, context);
}

void ui_warning_dialog_cancel(UiWarningDialog *dialog) {
    if (!dialog) {
        return;
    }
    dialog->choice = UI_WARNING_CANCEL;
    if (!dialog->closing) {
        dialog->closing = 1;
        ui_screen_close(dialog->screen.object);
    }
}
