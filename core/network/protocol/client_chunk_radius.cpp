#include "native_packet_views.h"
#include "client_chunk_radius.h"
#include <cstddef>
#include "../network_views.h"
#include "../../hook_manager.h"
#include "../../settings/render_distance.h"
#include "../../state.h"

constinit static NuMC3DS_Hook radius_hook{};
constinit static int requested_radius{}, accepted_radius{};

int client_chunk_radius_configured() {
    void *options = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    int radius = render_distance_get(options);
    int minimum = render_distance_minimum();
    int maximum = render_distance_maximum();
    if (radius < minimum) {
        radius = minimum;
    }
    return radius > maximum ? maximum : radius;
}

void client_chunk_radius_request(void *packet) {
    NativeChunkRadiusPacketView *request = static_cast<NativeChunkRadiusPacketView *>(packet);
    int radius = client_chunk_radius_configured();
    if (request->radius > 0 && request->radius < radius) {
        radius = request->radius;
    }
    request->radius = requested_radius = radius;
    accepted_radius = 0;
}

static int effective_radius() {
    int radius = client_chunk_radius_configured();
    if (requested_radius > 0 && requested_radius < radius) {
        radius = requested_radius;
    }
    if (accepted_radius > 0 && accepted_radius < radius) {
        radius = accepted_radius;
    }
    return radius;
}

static void on_radius_updated(void *handler, void *, void *packet) {
    NativeChunkRadiusPacketView *response = static_cast<NativeChunkRadiusPacketView *>(packet);
    int offered = response->radius;
    int limit = effective_radius();
    if (offered < 1 || offered > limit) {
        response->radius = limit;
    }
    accepted_radius = response->radius;
    void *level = static_cast<ClientNetworkHandlerView *>(handler)->level;
    void *player = level ? reinterpret_cast<void *(*)(void *)>(SEAM_Level_findFirstPlayer)(level) : nullptr;
    if (player) {
        /* MCPE 1.1.5 applies the acknowledged radius plus one to the player view */
        reinterpret_cast<void (*)(void *, u32)>(SEAM_Player_setChunkRadius)(player, accepted_radius + 1);
    }
    response->radius = offered;
}

int client_chunk_radius_install() {
    return hook_install_layer_pair(&radius_hook, SEAM_ClientNetworkHandler_handleChunkRadiusUpdatedPacket,
                                   on_radius_updated, 0xE92D4010u, 0xE5921008u);
}
