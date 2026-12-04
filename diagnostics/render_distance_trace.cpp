#include "game_views.h"
#include "sd_logger.h"
#include "render_distance_trace.h"
#include "../core/hook_manager.h"
#include "../core/state.h"

enum {
    CAMERA_CHUNK_RADIUS = 0x200,

    PLAYER_REQUESTED_RADIUS = 0x1BBC,
    PLAYER_GRANTED_RADIUS = 0x1974,
    PLAYER_CHUNK_SOURCE = 0x11E4,
    SOURCE_CHUNK_RADIUS = 0x9C,
    CAMERA_GRID_X = 0x258,
    CAMERA_GRID_Z = 0x260,
    CAMERA_EFFECTIVE_DISTANCE = 0x208,
    CAMERA_FOG_START = 0x1D4,
    CAMERA_FOG_END = 0x1D8,
    CAMERA_LIQUID_STATE = 0x365,
};

constinit static void *last_camera{};
static int last_radius = -1;
constinit static unsigned sample_frames{};

static void field(char *line, unsigned capacity, unsigned *length, const char *name, int value) {
    append(line, capacity, length, name);
    append_int(line, capacity, length, value);
}

static void pre_render_update(void *camera, void *context, void *parameters) {
    reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_LevelRendererCamera_preRenderUpdate)(camera, context,
                                                                                                 parameters);
    if (!sd_logger_enabled()) {
        return;
    }
    int radius = *reinterpret_cast<const int *>(static_cast<const u8 *>(camera) + CAMERA_CHUNK_RADIUS);
    if (camera != last_camera || radius != last_radius) {
        last_camera = camera;
        last_radius = radius;
        sample_frames = 0;
    } else if (sample_frames != 60 && sample_frames != 300) {
        if (sample_frames <= 300) {
            sample_frames++;
        }
        return;
    }
    sample_frames++;
    char line[320];
    unsigned length = 0;
    line[0] = 0;
    append(line, sizeof(line), &length, "NuMC3DS render-distance");
    void *options = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    field(line, sizeof(line), &length, " option=", options ? static_cast<OptionsView *>(options)->render_distance : -1);
    field(line, sizeof(line), &length, " blocks=", radius);
    const u8 *client =
        static_cast<const u8 *>(*static_cast<MinecraftGameView *>(s->host.minecraft_game)->clients_begin);
    const u8 *player =
        static_cast<const u8 *>(client ? reinterpret_cast<const ClientInstanceView *>(client)->player : nullptr);
    if (player) {
        field(line, sizeof(line), &length,
              " requested=", *reinterpret_cast<const int *>(player + PLAYER_REQUESTED_RADIUS));
        field(line, sizeof(line), &length, " granted=", *reinterpret_cast<const int *>(player + PLAYER_GRANTED_RADIUS));
        const u8 *source = *reinterpret_cast<const u8 *const *>(player + PLAYER_CHUNK_SOURCE);
        if (source) {
            field(line, sizeof(line), &length,
                  " source=", *reinterpret_cast<const int *>(source + SOURCE_CHUNK_RADIUS));
        }
    }
    field(line, sizeof(line), &length,
          " grid-x=", *reinterpret_cast<const int *>(static_cast<const u8 *>(camera) + CAMERA_GRID_X));
    field(line, sizeof(line), &length,
          " grid-z=", *reinterpret_cast<const int *>(static_cast<const u8 *>(camera) + CAMERA_GRID_Z));
    field(line, sizeof(line), &length, " effective=",
          static_cast<int>(
              *reinterpret_cast<const float *>(static_cast<const u8 *>(camera) + CAMERA_EFFECTIVE_DISTANCE)));
    field(line, sizeof(line), &length, " fog-start=",
          static_cast<int>(*reinterpret_cast<const float *>(static_cast<const u8 *>(camera) + CAMERA_FOG_START)));
    field(line, sizeof(line), &length, " fog-end=",
          static_cast<int>(*reinterpret_cast<const float *>(static_cast<const u8 *>(camera) + CAMERA_FOG_END)));
    field(line, sizeof(line), &length, " liquid=", *(static_cast<const u8 *>(camera) + CAMERA_LIQUID_STATE));
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

int render_distance_trace_install() {
    return hook_manager_patch_call(SEAM_LevelRendererPlayer_preRenderUpdateCall, 0xEBFFE334u,
                                   reinterpret_cast<u32>(pre_render_update));
}
