#include "binding_capture.h"
#include "controller_buttons.h"
#include "remapping_layout.h"
#include "hook_manager.h"

enum {
    HANDLER_MAPPERS_BEGIN = 0xB4,
    HANDLER_MAPPERS_END = 0xB8,
    MAPPER_CAPTURE_MODE = 0xC,
    CLIENT_INPUT_HANDLER = 0x10,
    HANDLER_EVENT_QUEUE = 0xAC,
};

constinit static NuMC3DS_Hook dequeue_hook{}, handler_dtor_hook{};
constinit static struct {
    void *handler, *options, *context;
    const char *action;
    BindingCaptured completed;
} capture{};

static void set_binding_mode(void *handler, int mode) {
    void **begin = *reinterpret_cast<void ***>(static_cast<u8 *>(handler) + HANDLER_MAPPERS_BEGIN);
    void **end = *reinterpret_cast<void ***>(static_cast<u8 *>(handler) + HANDLER_MAPPERS_END);
    for (void **mapper = begin; mapper && mapper < end; mapper++) {
        *reinterpret_cast<int *>(static_cast<u8 *>(*mapper) + MAPPER_CAPTURE_MODE) = mode;
    }
}

void binding_capture_end() {
    if (capture.handler) {
        set_binding_mode(capture.handler, 0);
    }
    zero(&capture, sizeof(capture));
}

int binding_capture_active() {
    return capture.action != nullptr;
}

void binding_capture_begin(void *client_input, void *options, const char *action, BindingCaptured completed,
                           void *context) {
    binding_capture_end();
    if (!client_input || !options || !action) {
        return;
    }
    capture.handler = *reinterpret_cast<void **>(static_cast<u8 *>(client_input) + CLIENT_INPUT_HANDLER);
    if (!capture.handler) {
        return;
    }
    capture.options = options;
    capture.action = action;
    capture.completed = completed;
    capture.context = context;
    set_binding_mode(capture.handler, 2);
}

/* Deliver RawInput (6) where the native queue is consumed, GameControllerMapper does acquisition, edge detection,
   and trigger thresholds, like Bedrock */
static int dequeue(void *queue, u8 *event) {
    int available = reinterpret_cast<int (*)(void *, void *)>(dequeue_hook.trampoline)(queue, event);
    if (available && capture.action &&
        queue == *reinterpret_cast<void **>(static_cast<u8 *>(capture.handler) + HANDLER_EVENT_QUEUE) &&
        event[0] == 6 && event[8] == 1) {
        int raw = *reinterpret_cast<int *>(event + 4);
        int key;
        if (event[9] == 5) {
            key = raw + 1;
        } else {
            if (event[9] == 6) {
                key = raw - 100;
            } else {
                key = 0;
            }
        }
        if (controller_button(key)) {
            BindingCaptured completed = capture.completed;
            void *context = capture.context;
            remapping_assign(capture.options, capture.action, key);
            binding_capture_end();
            if (completed) {
                completed(context);
            }
        }
    }
    return available;
}

static void *destroy_handler(void *handler) {
    if (capture.handler == handler) {
        binding_capture_end();
    }
    return (reinterpret_cast<void *(*)(void *)>(handler_dtor_hook.trampoline))(handler);
}

int binding_capture_install() {
    int result = hook_install_pair(&dequeue_hook, SEAM_InputEventQueue_dequeue, dequeue, 0xE92D4010u, 0xE5902020u);
    if (result) {
        return result;
    }
    return hook_install_pair(&handler_dtor_hook, SEAM_InputHandler_dtor, destroy_handler, 0xE92D40F0u, 0xE28040F0u);
}
