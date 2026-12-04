#include "sd_logger.h"
#include "multiplayer_sound_trace.h"
#include "network_debug.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"
#include "../core/network/session/transport_selector.h"

enum {
    LEVEL_CLIENT_SIDE = 0x1674,
};

enum {
    ENTITY_LEVEL = 0x1A0,
    ENTITY_POSITION_X = 0x1C0,
    ENTITY_POSITION_Z = 0x1C8,
    ENTITY_PREVIOUS_X = 0x1CC,
    ENTITY_PREVIOUS_Z = 0x1D4,
    ENTITY_WALK_DISTANCE = 0x2D4,
    ENTITY_NEXT_STEP = 0x2D8,
    SOUND_PACKET_TYPE = 0x18,
    SOUND_PACKET_DATA = 0x14,
};

enum { STEP_SOURCES = 8 };

struct StepSource {
    void *entity;
    u32 vtable, count, client, maximum_delta_squared, distance, next_step;
};
constinit static StepSource sources[STEP_SOURCES]{};
struct StepPacket {
    u32 position[3], entity_type, data, count;
};
constinit static StepPacket packets[STEP_SOURCES]{};
constinit static u32 received{}, client_received{}, sent_steps{}, overflow{}, last_report{};
constinit static NuMC3DS_Hook sound_hook{}, receive_hook{}, client_receive_hook{};

static void on_sound(void *entity, int event, void *position, int data) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *, int, void *, int)>(sound_hook.trampoline)(entity, event, position, data);
        return;
    }
    if (event == 2) {
        StepSource *sample = nullptr;
        for (u32 i = 0; i < STEP_SOURCES; i++) {
            if (!sources[i].entity || sources[i].entity == entity) {
                sample = &sources[i];
                break;
            }
        }
        if (sample) {
            const u8 *actor = static_cast<const u8 *>(entity);
            const u8 *level = *reinterpret_cast<const u8 *const *>(actor + ENTITY_LEVEL);
            float dx = *reinterpret_cast<const float *>(actor + ENTITY_POSITION_X) -
                       *reinterpret_cast<const float *>(actor + ENTITY_PREVIOUS_X);
            float dz = *reinterpret_cast<const float *>(actor + ENTITY_POSITION_Z) -
                       *reinterpret_cast<const float *>(actor + ENTITY_PREVIOUS_Z);
            float squared = (dx * dx + dz * dz) * 1000.0f;
            u32 delta = squared >= 0 && squared < 4294967040.0f ? static_cast<u32>(squared) : ~0u;
            sample->entity = entity;
            sample->vtable = *reinterpret_cast<const u32 *>(actor);
            sample->client = level && level[LEVEL_CLIENT_SIDE];
            sample->count++;
            if (delta > sample->maximum_delta_squared) {
                sample->maximum_delta_squared = delta;
            }
            sample->distance = *reinterpret_cast<const u32 *>(actor + ENTITY_WALK_DISTANCE);
            sample->next_step = *reinterpret_cast<const u32 *>(actor + ENTITY_NEXT_STEP);
        } else {
            overflow++;
        }
    }
    reinterpret_cast<void (*)(void *, int, void *, int)>(sound_hook.trampoline)(entity, event, position, data);
}

static void on_received(void *handler, void *identifier, void *packet) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *, void *, void *)>(receive_hook.trampoline)(handler, identifier, packet);
        return;
    }
    if (*(static_cast<u8 *>(packet) + 6) == 2) {
        received++;
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(receive_hook.trampoline)(handler, identifier, packet);
}

static void on_client_received(void *handler, void *identifier, void *packet) {
    if (!sd_logger_enabled()) {
        reinterpret_cast<void (*)(void *, void *, void *)>(client_receive_hook.trampoline)(handler, identifier, packet);
        return;
    }
    if (*(static_cast<u8 *>(packet) + 6) == 2) {
        client_received++;
        const u32 *position = reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) + 8);
        u32 type = *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) + SOUND_PACKET_TYPE);
        u32 data = *reinterpret_cast<const u32 *>(static_cast<const u8 *>(packet) + SOUND_PACKET_DATA);
        for (u32 i = 0; i < STEP_SOURCES; i++) {
            StepPacket *sample = &packets[i];
            if (!sample->count || (sample->entity_type == type && sample->data == data &&
                                   !__builtin_memcmp(sample->position, position, sizeof(sample->position)))) {
                cp(sample->position, position, sizeof(sample->position));
                sample->entity_type = type;
                sample->data = data;
                sample->count++;
                break;
            }
        }
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(client_receive_hook.trampoline)(handler, identifier, packet);
}

void multiplayer_sound_trace_sent(u32 id, const void *packet) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (id == 25 && *(static_cast<const u8 *>(packet) + 6) == 2) {
        sent_steps++;
    }
}

void multiplayer_sound_trace_report() {
    if (!sd_logger_enabled()) {
        return;
    }
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    if (!last_report) {
        last_report = now;
        return;
    }
    if (now - last_report < 2000) {
        return;
    }
    int active = received || client_received || sent_steps || overflow;
    for (u32 i = 0; i < STEP_SOURCES; i++) {
        active |= sources[i].count != 0;
    }
    if (active) {
        if (net_log_open(NET_LOG_INFO, "footsteps", "window")) {
            net_log_text("transport", transport_selector_kind() == TRANSPORT_IP ? "ip" : "offline");
            net_log_dec("elapsed_ms", now - last_report);
            net_log_dec("received", received);
            net_log_dec("client_received", client_received);
            net_log_dec("sent_steps", sent_steps);
            net_log_dec("overflow", overflow);
            net_log_close();
        }
        for (u32 i = 0; i < STEP_SOURCES; i++) {
            const StepSource *sample = &sources[i];
            if (!sample->count) {
                continue;
            }
            if (net_log_open(NET_LOG_INFO, "footsteps", "source")) {
                net_log_hex("entity", reinterpret_cast<u32>(sample->entity));
                net_log_hex("vtable", sample->vtable);
                net_log_dec("client", sample->client);
                net_log_dec("count", sample->count);
                net_log_dec("max_delta_squared_x1000", sample->maximum_delta_squared);
                net_log_hex("walk_distance_f32", sample->distance);
                net_log_dec("next_step", sample->next_step);
                net_log_close();
            }
        }
    }
    for (u32 i = 0; i < STEP_SOURCES; i++) {
        if (packets[i].count) {
            const StepPacket *sample = &packets[i];
            if (net_log_open(NET_LOG_INFO, "footsteps", "client_packet")) {
                net_log_dec("count", sample->count);
                net_log_hex("entity_type", sample->entity_type);
                net_log_hex("data", sample->data);
                net_log_hex("x_f32", sample->position[0]);
                net_log_hex("y_f32", sample->position[1]);
                net_log_hex("z_f32", sample->position[2]);
                net_log_close();
            }
        }
    }
    zero(packets, sizeof(packets));
    zero(sources, sizeof(sources));
    received = client_received = sent_steps = overflow = 0;
    last_report = now;
}

int multiplayer_sound_trace_install() {
    if (hook_install_pair(&sound_hook, SEAM_Entity_playSound, on_sound, 0xE92D47F0u, 0xE1A04000u)) {
        return -1;
    }
    if (hook_install_pair(&client_receive_hook, SEAM_ClientNetworkHandler_handleLevelSoundEventPacket,
                          on_client_received, 0xE52DE004u, 0xE5900018u)) {
        return -1;
    }
    return hook_install_pair(&receive_hook, SEAM_ServerNetworkHandler_handleLevelSoundEventPacket, on_received,
                             0xE92D4070u, 0xE24DD010u);
}
