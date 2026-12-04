#include "game_views.h"
#include "../../ui/vanilla/progress_screen_ui.h"
#include "loading_preloads.h"
#include "../../state.h"
#include "../../seams.h"

enum {
    SOUND_ENGINE_TEXTURES_READY = 0x1AE,
};

void loading_preloads_tick(void *context, int ready_chunks) {
    if (!progress_screen_ui_current_screen()) {
        return;
    }
    void *game = *reinterpret_cast<void **>(static_cast<u8 *>(progress_screen_ui_current_screen()) + 4);
    if (reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game) != context) {
        return;
    }
    PlayerView *player = static_cast<PlayerView *>(context);
    LevelView *level = static_cast<LevelView *>(player->entity.level);
    u8 *sound = *reinterpret_cast<u8 **>(static_cast<u8 *>(game) + SEAM_MinecraftGame_soundEngineOffset);
    if (!level || !sound) {
        return;
    }
    if (level->client_side) {
        /* native loading queues the deferred sound groups only while hosting (stage 2), without this, a session
           that joins a server before loading any local world never loads them, the native call runs once */
        reinterpret_cast<void (*)(void *)>(SEAM_MinecraftGame_startSoundPreloadOnce)(game);
        return;
    }
    if (ready_chunks >= 114 || player->loading_stage != 2 || !player->loading || !sound[SOUND_ENGINE_TEXTURES_READY]) {
        return;
    }

    /* Texture-group work stays on the native player-tick thread and overlaps pending chunk jobs, Loot-cache mutation
       keeps its native ordering because chunk generation can read that cache through entity creation */
    if (!player->textures_preloaded) {
        reinterpret_cast<void (*)(void *)>(SEAM_EntityRenderer_preloadEntityTextures)(game);
        player->textures_preloaded = 1;
    }
}
