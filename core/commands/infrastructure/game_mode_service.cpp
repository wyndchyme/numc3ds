#include "../game_mode_service.h"
#include "../entity_classification.h"
#include "../native_types.h"
#include "../../internal.h"

int command_game_mode_label(char *out, unsigned capacity, int game_mode) {
    static constexpr const char *labels[] = {"%gameMode.survival", "%gameMode.creative", "%gameMode.adventure"};
    if (!out || !capacity) {
        return 0;
    }
    out[0] = 0;
    if (game_mode >= 0 && game_mode < 3) {
        copy_text(out, labels[game_mode], capacity - 1);
    }
    return out[0] != 0;
}

int command_game_mode_apply(void *player, int mode) {
    if (!player || !command_entity_is_player(player)) {
        return 0;
    }
    reinterpret_cast<PlayerSetGameType>(
        (*static_cast<void ***>(player))[SEAM_Player_setGameTypeVtableSlot / sizeof(void *)])(player, mode);
    return 1;
}
