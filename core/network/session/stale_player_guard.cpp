#include "stale_player_guard.h"
#include "../../game_views.h"
#include "../../hook_manager.h"
#include "../../seams.h"

constinit static NuMC3DS_Hook target_input_hook{};

static void on_process_player_target_input(void *client) {
    auto *view = static_cast<ClientInstanceView *>(client);
    void *player = view ? view->player : nullptr;
    /* freed or reused memory no longer has the LocalPlayer vtable */
    if (player && *static_cast<const u32 *>(player) != SEAM_LocalPlayer_vtable) {
        view->player = nullptr;
        return;
    }
    reinterpret_cast<void (*)(void *)>(target_input_hook.trampoline)(client);
}

int stale_player_guard_install() {
    return hook_install_pair(&target_input_hook, SEAM_ClientInstance_processPlayerTargetInput,
                             on_process_player_target_input, 0xE92D4FF0u, 0xE24DD01Cu);
}
