#include "network/network_views.h"
#include "game_views.h"
#include "../../seams.h"
#include "world_session_lifecycle.h"
#include "../../rt.h"

void world_session_lifecycle_leave(void *game) {
    void *multiplayer = static_cast<MinecraftGameView *>(game)->multiplayer;
    if (multiplayer && static_cast<MultiplayerServiceView *>(multiplayer)->host) {
        reinterpret_cast<void (*)(void *, u32)>(SEAM_MultiplayerService_setPeer)(multiplayer, 0);
    }
}
