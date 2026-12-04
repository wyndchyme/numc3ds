#include "ui_heap.h"
#include "server_remove_prompt.h"
#include "ui_confirmation.h"
#include "state.h"

struct ServerRemovePrompt {
    UiConfirmation *dialog;
    ServerRemoveComplete complete;
    void *context;
};

static void completed(void *context, UiConfirmationChoice choice) {
    ServerRemovePrompt *prompt = static_cast<ServerRemovePrompt *>(context);
    ServerRemoveComplete complete = prompt->complete;
    void *target = prompt->context;
    ui_heap_free(prompt);
    if (complete) {
        complete(target, choice == UI_CONFIRM_YES);
    }
}

ServerRemovePrompt *server_remove_prompt_open(void *owner, ServerRemoveComplete complete, void *context) {
    if (!complete) {
        return nullptr;
    }
    ServerRemovePrompt *prompt = static_cast<ServerRemovePrompt *>(ui_heap_alloc(sizeof(*prompt)));
    if (!prompt) {
        return nullptr;
    }
    prompt->complete = complete;
    prompt->context = context;
    prompt->dialog =
        ui_confirmation_open(owner, "addExternalServerScreen.removeButtonLabel",
                             "addExternalServerScreen.removeConfirmation", "gui.ok", "gui.cancel", completed, prompt);
    if (!prompt->dialog) {
        ui_heap_free(prompt);
        return nullptr;
    }
    return prompt;
}

void server_remove_prompt_cancel(ServerRemovePrompt *prompt) {
    if (prompt) {
        prompt->complete = nullptr;
        ui_confirmation_cancel(prompt->dialog);
    }
}
