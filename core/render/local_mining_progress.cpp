#include "game_views.h"
#include "local_mining_progress.h"
#include "../hook_manager.h"
#include "../rt.h"

enum {
    RENDERER_CLIENT = 0xf14,
    RENDERER_PLAYER = 0xf18,
    CLIENT_MINECRAFT = 0x1c,
    MODE_POSITION = 0xc,
    MODE_PROGRESS = 0x1c,
    EFFECT_TREE = 0xe60,
    TREE_ROOT = 4,
    TREE_LEFT = 8,
    TREE_RIGHT = 12,
    EFFECT_POSITION = 0x10,
    EFFECT_PROGRESS = 0x20
};

constinit static NuMC3DS_Hook update_hook{};
constinit static struct {
    void *renderer;
    void *mode;
    void *player;
    int position[3];
    int active;
} local_target{};

static int same_position(const int *a, const int *b) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

/* native BlockPos ordering uses unsigned modular arithmetic */
static unsigned position_key(const int *position) {
    return static_cast<unsigned>(position[0]) * 4488445u * 2u + static_cast<unsigned>(position[1]) * 981131u +
           static_cast<unsigned>(position[2]);
}

static u8 *find_effect(void *renderer, const int *position) {
    const u8 *header = *reinterpret_cast<const u8 *const *>(static_cast<u8 *>(renderer) + EFFECT_TREE);
    u8 *node = *reinterpret_cast<u8 *const *>(header + TREE_ROOT);
    unsigned wanted = position_key(position);
    while (node) {
        const int *stored = reinterpret_cast<const int *>(node + EFFECT_POSITION);
        unsigned key = position_key(stored);
        if (key == wanted) {
            return stored[0] == position[0] && stored[1] == position[1] && stored[2] == position[2] ? node : nullptr;
        }
        node = *reinterpret_cast<u8 **>(node + (wanted < key ? TREE_LEFT : TREE_RIGHT));
    }
    return nullptr;
}

static void update(void *renderer) {
    reinterpret_cast<void (*)(void *)>(update_hook.trampoline)(renderer);
    void *client = *reinterpret_cast<void **>(static_cast<u8 *>(renderer) + RENDERER_CLIENT);
    void *minecraft = *reinterpret_cast<void **>(static_cast<u8 *>(client) + CLIENT_MINECRAFT);
    void *mode = reinterpret_cast<void *(*)(void *)>(SEAM_Minecraft_getGameMode)(minecraft);
    void *player = *reinterpret_cast<void **>(static_cast<u8 *>(renderer) + RENDERER_PLAYER);
    if (local_target.renderer != renderer || local_target.player != player) {
        local_target.active = 0;
    }
    const int *position = mode ? reinterpret_cast<const int *>(static_cast<u8 *>(mode) + MODE_POSITION) : nullptr;
    float progress = mode ? *reinterpret_cast<const float *>(static_cast<u8 *>(mode) + MODE_PROGRESS) : 0.0f;
    if (local_target.active &&
        (local_target.mode != mode || progress <= 0.0f || !same_position(local_target.position, position))) {
        if (find_effect(renderer, local_target.position)) {
            reinterpret_cast<void (*)(void *, const int *)>(SEAM_LevelRendererPlayer_removeDestroyBlock)(
                renderer, local_target.position);
        }
        local_target.active = 0;
    }
    if (!mode || !player || progress <= 0.0f) {
        return;
    }
    u8 *effect = find_effect(renderer, position);
    if (!effect) {
        void *region = static_cast<EntityView *>(player)->region;
        void *block = reinterpret_cast<void *(*)(void *, const int *)>(SEAM_BlockSource_getBlock)(region, position);
        float rate =
            reinterpret_cast<float (*)(void *, void *, void *)>(SEAM_GameMode_getDestroyRate)(mode, player, block);
        reinterpret_cast<void (*)(void *, const int *, float)>(SEAM_LevelRendererPlayer_addDestroyBlock)(
            renderer, position, rate);
        effect = find_effect(renderer, position);
    }
    /* remote effects keep their event-driven rates, this target belongs to the local GameMode, which already
       accounts for tools and active effects */
    if (effect) {
        *reinterpret_cast<float *>(effect + EFFECT_PROGRESS) = progress;
        local_target.renderer = renderer;
        local_target.mode = mode;
        local_target.player = player;
        cp(local_target.position, position, sizeof(local_target.position));
        local_target.active = 1;
    }
}

int local_mining_progress_install() {
    return hook_install_layer_pair(&update_hook, SEAM_LevelRendererPlayer_updateDestroyProgress, update, 0xE92D4030u,
                                   0xE1A04000u);
}
