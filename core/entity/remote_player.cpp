#include "game_views.h"
#include "remote_player.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../state.h"

using PlayerDieFn = void (*)(void *, void *);
using MobDieFn = void (*)(void *, void *);

constinit static NuMC3DS_Hook remote_player_die_hook{};

static void on_player_die(void *player, void *source) {
    if (!player) {
        return;
    }
    if (*static_cast<u32 *>(player) == SEAM_RemotePlayer_vtable ||
        static_cast<PlayerView *>(player)->packet_sender == nullptr) {
        reinterpret_cast<MobDieFn>(SEAM_Mob_die)(player, source);
        return;
    }
    reinterpret_cast<PlayerDieFn>(remote_player_die_hook.trampoline)(player, source);
}

int remote_player_install_hooks() {
    remote_player_die_hook.target = SEAM_Player_die;
    remote_player_die_hook.replacement = reinterpret_cast<u32>(on_player_die);
    remote_player_die_hook.expected[0] = 0xE92D4070u;
    remote_player_die_hook.expected[1] = 0xE1A06001u;
    return s->host.install_hook(&remote_player_die_hook);
}
