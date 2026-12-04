#include "end_fight_heights.h"
#include "../../hook_manager.h"
#include "../../seams.h"

int end_fight_heights_install() {
    // MCPE caps flight nodes at 128 and starts the dragon at the same height
    int result = hook_manager_patch_pointer(SEAM_EndDragon_pathHeightLimitLoad, 0xE3A00040u, 0xE3A00080u);
    if (!result) {
        result = hook_manager_patch_pointer(SEAM_EndDragon_pathHeightLimitCompare, 0xE3500040u, 0xE3500080u);
    }
    return result ? result : hook_manager_patch_pointer(SEAM_EndFight_initialDragonHeight, 0xE3A01040u, 0xE3A01080u);
}
