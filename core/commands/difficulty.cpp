#include "../internal.h"
#include "native_command_context.h"
#include "native_property_bag.h"
#include "command_packets.h"

int cmd_difficulty(void *, void *level, void *game, const char *) {
    const NativeCommandContext *context = native_command_context_current();
    int gm;
    const char *diff_name;
    if (!context || !level || !game) {
        return fail_syntax();
    }
    const char *sub = native_bag_get_string(context->input_bag, "difficulty");
    if (sub) {
        if (str_case_eq(sub, "peaceful") || str_case_eq(sub, "p")) {
            gm = 0;
        } else if (str_case_eq(sub, "easy") || str_case_eq(sub, "e")) {
            gm = 1;
        } else if (str_case_eq(sub, "normal") || str_case_eq(sub, "n")) {
            gm = 2;
        } else if (str_case_eq(sub, "hard") || str_case_eq(sub, "h")) {
            gm = 3;
        } else {
            return fail_syntax();
        }
    } else if (!native_bag_get_int(context->input_bag, "difficulty", &gm) || gm < 0 || gm > 3) {
        return fail_syntax();
    }
    void **vtable = *static_cast<void ***>(level);
    void *options = reinterpret_cast<MinecraftGameGetOptionsFn>(SEAM_MinecraftGame_getOptions)(game);
    if (!vtable || !options) {
        return fail_command(command_failed);
    }
    reinterpret_cast<LevelSetInt>(vtable[SEAM_Level_setDifficultyVtableOffset / 4])(level, gm);
    reinterpret_cast<OptionsSetIntFn>(SEAM_Options_setInt)(options,
                                                           reinterpret_cast<const void *>(SEAM_Options_difficulty), gm);
    command_packet_broadcast_difficulty(level, gm);
    switch (gm) {
        case 0:
            diff_name = "PEACEFUL";
            break;
        case 1:
            diff_name = "EASY";
            break;
        case 2:
            diff_name = "NORMAL";
            break;
        default:
            diff_name = "HARD";
            break;
    }
    native_command_context_output_string("difficulty", diff_name);
    return 1;
}
