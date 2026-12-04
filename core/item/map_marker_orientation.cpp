#include "../seams.h"
#include "map_marker_orientation.h"
#include "../internal.h"

using DecorationCtor = void *(*)(void *, u8, u8, u8, u8, const void *, const void *);
constinit static NuMC3DS_Hook marker_hook{};
constinit static NuMC3DS_Hook player_type_hook{};

/* entry: r0 is the player-decoration source, return r1 = marker type
   and r0 = SP+0x20 for native construction, preserve r2 and SP, flags are volatile */
[[gnu::naked]] static void select_player_type() {
    __asm__ volatile(
        "ldrb r1, [r0, #0x40]\n"
        "push {r2}\n"
        "ldrb r2, [r0]\n"
        "cmp r2, #0\n"
        "cmpeq r1, #2\n"
        "movls r1, #0\n"
        "pop {r2}\n"
        "add r0, sp, #0x20\n"
        "ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItemSavedData_playerDecorationResume) "\n");
}

static void *on_construct(void *decoration, u8 type, u8 x, u8 y, u8 rotation, const void *label, const void *color) {
    if (type == 1) {
        rotation = (rotation + 8) & 15;
    }
    return (reinterpret_cast<DecorationCtor>(marker_hook.trampoline))(decoration, type, x, y, rotation, label, color);
}

int map_marker_orientation_install() {
    marker_hook.target = SEAM_MapDecoration_constructor;
    marker_hook.expected[0] = 0xE92D5FF0u;
    marker_hook.expected[1] = 0xE1A04000u;
    marker_hook.replacement = reinterpret_cast<u32>(on_construct);
    int result = s->host.install_hook(&marker_hook);
    if (result) {
        return result;
    }
    player_type_hook.target = SEAM_MapItemSavedData_playerDecorationHook;
    player_type_hook.expected[0] = 0xE5D01040u;
    player_type_hook.expected[1] = 0xE28D0020u;
    player_type_hook.replacement = reinterpret_cast<u32>(select_player_type);
    return s->host.install_hook(&player_type_hook);
}
