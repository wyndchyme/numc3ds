#include "ui_heap.h"
#include "ui_confirmation.h"
#include "ui_runtime.h"
#include "ui_localize.h"
#include "ui_native_vtable.h"
#include "ui_screen_vtables.h"
#include "ui_seam_bridge.h"
#include "state.h"

enum { CONFIRM_SCREEN_BYTES = 0xB8, CONFIRM_VTABLE_BYTES = 0x1A4, CONFIRM_RESULT_SLOT = 104 };

using ConfirmScreenCtorFn = void *(*)(void *, void *, void *, void *, const void *, const void *, const void *,
                                      const void *, int);

struct UiConfirmation {
    UiConfirmation *next;
    UiShared screen;
    UiNativeVtable vtable;
    UiConfirmationComplete complete;
    void *context;
    UiConfirmationChoice choice;
    int back_requested;
    int closing;
};

constinit static UiConfirmation *prompts{};

static UiConfirmation *find_prompt(void *screen) {
    for (UiConfirmation *prompt = prompts; prompt; prompt = prompt->next) {
        if (prompt->screen.object == screen) {
            return prompt;
        }
    }
    return nullptr;
}

static void on_confirm(void *screen, int accepted) {
    UiConfirmation *prompt = find_prompt(screen);
    if (!prompt || prompt->closing) {
        return;
    }
    prompt->closing = 1;
    if (prompt->back_requested) {
        prompt->choice = UI_CONFIRM_CANCEL;
    } else if (accepted) {
        prompt->choice = UI_CONFIRM_YES;
    } else {
        prompt->choice = UI_CONFIRM_NO;
    }
    ui_screen_close(screen);
}

static int on_back(void *screen, int reason) {
    UiConfirmation *prompt = find_prompt(screen);
    const void *const *original;
    if (!prompt) {
        return 0;
    }
    if (reason == 0) {
        prompt->back_requested = 1;
    }
    original = static_cast<const void *const *>(prompt->vtable.source_entries);
    return (reinterpret_cast<int (*)(void *, int)>(original[SCREEN_VTBL_ON_BACK]))(screen, reason);
}

static void on_closed(void *screen) {
    UiConfirmation *prompt = find_prompt(screen);
    const void *const *original;
    if (!prompt) {
        return;
    }
    UiConfirmationComplete complete;
    complete = prompt->complete;
    void *context;
    context = prompt->context;
    UiConfirmationChoice choice;
    choice = prompt->choice;
    prompt->complete = nullptr;
    original = static_cast<const void *const *>(prompt->vtable.source_entries);
    for (UiConfirmation **entry = &prompts; *entry; entry = &(*entry)->next) {
        if (*entry == prompt) {
            *entry = prompt->next;
            break;
        }
    }
    /* the screen manager still holds its reference while delivering closed, so restore the native table before we
       drop ours */
    *static_cast<const void **>(screen) = prompt->vtable.source_entries;
    (reinterpret_cast<void (*)(void *)>(original[SCREEN_VTBL_CLOSED]))(screen);
    ui_shared_release(&prompt->screen);
    ui_native_vtable_destroy(&prompt->vtable);
    ui_heap_free(prompt);
    if (complete) {
        complete(context, choice);
    }
}

UiConfirmation *ui_confirmation_open(void *owner, const char *title_key, const char *message_key, const char *yes_key,
                                     const char *no_key, UiConfirmationComplete complete, void *context) {
    void *game = ui_screen_game(owner);
    void *client = ui_screen_client(owner);
    u32 title = 0;
    u32 message = 0;
    u32 yes = 0;
    u32 no = 0;
    if (!game || !client || !complete) {
        return nullptr;
    }
    UiConfirmation *prompt;
    prompt = static_cast<UiConfirmation *>(ui_heap_alloc(sizeof(*prompt)));
    if (!prompt) {
        return nullptr;
    }
    zero(prompt, sizeof(*prompt));
    prompt->complete = complete;
    prompt->context = context;
    prompt->choice = UI_CONFIRM_CANCEL;
    int localized = ui_localized_string(title_key, nullptr, &title);
    if (localized) {
        localized = ui_localized_string(message_key, nullptr, &message);
    }
    if (localized) {
        localized = ui_localized_string(yes_key, nullptr, &yes);
    }
    if (localized) {
        localized = ui_localized_string(no_key, nullptr, &no);
    }
    void *memory = localized ? ui_seam_heap_alloc(CONFIRM_SCREEN_BYTES) : nullptr;
    void *screen = memory ? (reinterpret_cast<ConfirmScreenCtorFn>(SEAM_ConfirmScreen_ctor))(
                                memory, game, client, owner, &title, &message, &yes, &no, 0)
                          : nullptr;
    if (title) {
        ui_seam_string_destroy(&title);
    }
    if (message) {
        ui_seam_string_destroy(&message);
    }
    if (yes) {
        ui_seam_string_destroy(&yes);
    }
    if (no) {
        ui_seam_string_destroy(&no);
    }
    if (!screen) {
        ui_heap_free(prompt);
        return nullptr;
    }
    if (!ui_shared_from_object(screen, &prompt->screen)) {
        ui_heap_free(prompt);
        return nullptr;
    }
    /* ConfirmScreen still does its own widgets, layout, rendering, and input, only the lifecycle callbacks and the
       result slot after its 0x1A0-byte Screen table are adapted */
    if (!ui_native_vtable_clone(&prompt->vtable, *static_cast<void **>(screen), CONFIRM_VTABLE_BYTES, 8) ||
        !ui_native_vtable_patch(&prompt->vtable, CONFIRM_RESULT_SLOT, reinterpret_cast<void *>(on_confirm), nullptr) ||
        !ui_native_vtable_patch(&prompt->vtable, SCREEN_VTBL_ON_BACK, reinterpret_cast<void *>(on_back), nullptr) ||
        !ui_native_vtable_patch(&prompt->vtable, SCREEN_VTBL_CLOSED, reinterpret_cast<void *>(on_closed), nullptr)) {
        ui_shared_release(&prompt->screen);
        ui_native_vtable_destroy(&prompt->vtable);
        ui_heap_free(prompt);
        return nullptr;
    }
    prompt->next = prompts;
    prompts = prompt;
    ui_native_vtable_apply(screen, 0, &prompt->vtable);
    (reinterpret_cast<void (*)(void *, UiShared *, int)>(SEAM_MinecraftGame_pushScreen))(game, &prompt->screen, 0);
    return prompt;
}

void ui_confirmation_cancel(UiConfirmation *prompt) {
    if (prompt) {
        prompt->choice = UI_CONFIRM_CANCEL;
        if (!prompt->closing) {
            prompt->closing = 1;
            ui_screen_close(prompt->screen.object);
        }
    }
}
