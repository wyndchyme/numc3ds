#include "../../../../diagnostics/messages.h"
#include "keyboard_input.h"

constinit static NuMC3DS_Hook state_keyboard_input_poll{};
constinit static void *input_controller{};

static void poll_controllers(void *controller) {
    input_controller = controller;
    (reinterpret_cast<ThisFn>(state_keyboard_input_poll.trampoline))(controller);
}

int keyboard_input_install_hook() {
    NuMC3DS_Hook *hook = &state_keyboard_input_poll;
    hook->target = SEAM_InputPlatform_pollControllers;
    hook->replacement = reinterpret_cast<u32>(poll_controllers);
    hook->expected[0] = 0xE92D4FF0u;
    hook->expected[1] = 0xE24DD054u;
    if (s->host.install_hook(hook)) {
        diagnostic_message(DIAGNOSTIC_CHAT_CONTROLLER_INPUT_HOOK_FAILED);
        return -15;
    }
    return 0;
}

int keyboard_input_sample(u32 *hold, u32 *trigger) {
    if (hold) {
        *hold = 0;
    }
    if (trigger) {
        *trigger = 0;
    }
    if (!input_controller) {
        return 0;
    }
    u8 *status = static_cast<u8 *>(input_controller) + SEAM_GameController_statusOffset;
    if (hold) {
        *hold = *reinterpret_cast<u32 *>(status + 8);
    }
    if (trigger) {
        *trigger = *reinterpret_cast<u32 *>(status + 12);
    }
    return 1;
}
