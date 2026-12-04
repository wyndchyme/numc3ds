#include "player_save.h"
#include "../hook_manager.h"
#include "../rt.h"

enum {
    LEVEL_DATA_GAME_MODE = 0xC8,
};

constinit static NuMC3DS_Hook game_mode_hook{};

void player_read_saved_game_mode(void *player, const void *tag) asm("player_read_saved_game_mode");
void player_read_saved_game_mode(void *player, const void *tag) {
    u32 name = 0;
    u32 scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&name, "PlayerGameMode", &scratch);
    int mode;
    if (reinterpret_cast<int (*)(const void *, const void *)>(SEAM_CompoundTag_contains)(tag, &name)) {
        mode = reinterpret_cast<int (*)(const void *, const void *)>(SEAM_CompoundTag_getInt)(tag, &name);
    } else {
        const void *level = reinterpret_cast<const void *(*)(void *)>(SEAM_Entity_getLevel)(player);
        mode = *reinterpret_cast<const int *>(static_cast<const u8 *>(level) + SEAM_Level_levelDataOffset +
                                              LEVEL_DATA_GAME_MODE);
    }
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&name);
    *reinterpret_cast<int *>(static_cast<u8 *>(player) + SEAM_Player_gameModeOffset) = mode;
}

/* entry: r4 is Player and [SP+0x60] is the save tag, save r0-r3/r12/lr
   around the reader, then restore r0/r1 from the native player/context
   SP and callee-saved registers remain in the native frame, flags are volatile */
[[gnu::naked]] static void on_read_game_mode() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r4\n"
        "ldr r1, [sp, #0x78]\n"
        "bl player_read_saved_game_mode\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr r0, [r4]\n"
        "ldr r1, [r5, #0x96c]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Player_readAdditionalSaveData_modeResume));
}

int player_save_install_hooks() {
    return hook_install_pair(&game_mode_hook, SEAM_Player_readAdditionalSaveData_modeHook, on_read_game_mode,
                             0xE5940000u, 0xE595196Cu);
}
