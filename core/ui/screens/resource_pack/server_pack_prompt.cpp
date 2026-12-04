#include "ui_heap.h"
#include "server_pack_prompt.h"
#include "ui_confirmation.h"
#include "state.h"

struct ServerPackPrompt {
    UiConfirmation *dialog;
    ServerPackPromptComplete complete;
    void *context;
    int required;
};

static void completed(void *context, UiConfirmationChoice choice) {
    ServerPackPrompt *prompt = static_cast<ServerPackPrompt *>(context);
    ServerPackPromptComplete complete = prompt->complete;
    void *target = prompt->context;
    ServerPackChoice result = choice == UI_CONFIRM_YES                       ? SERVER_PACK_DOWNLOAD
                              : choice == UI_CONFIRM_NO && !prompt->required ? SERVER_PACK_SKIP
                                                                             : SERVER_PACK_CANCEL;
    ui_heap_free(prompt);
    if (complete) {
        complete(target, result);
    }
}

ServerPackPrompt *server_pack_prompt_open(void *owner, int required, ServerPackPromptComplete complete, void *context) {
    if (!complete) {
        return nullptr;
    }
    ServerPackPrompt *prompt = static_cast<ServerPackPrompt *>(ui_heap_alloc(sizeof(*prompt)));
    if (!prompt) {
        return nullptr;
    }
    prompt->complete = complete;
    prompt->context = context;
    prompt->required = required;
    prompt->dialog = ui_confirmation_open(owner, "progressScreen.dialog.title.resourcePack",
                                          required ? "progressScreen.dialog.message.resourcePackRequired"
                                                   : "progressScreen.dialog.message.resourcePackOptional",
                                          "gui.yes", "gui.no", completed, prompt);
    if (!prompt->dialog) {
        ui_heap_free(prompt);
        return nullptr;
    }
    return prompt;
}

void server_pack_prompt_cancel(ServerPackPrompt *prompt) {
    if (prompt) {
        prompt->complete = nullptr;
        ui_confirmation_cancel(prompt->dialog);
    }
}
