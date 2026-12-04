#include "world/world_views.h"

#include "game_views.h"
#include "server_chunk_sender.h"
#include "../protocol/chunk_network_codec.h"
#include "../../../diagnostics/network_performance.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../rt.h"

enum {
    CHUNK_SOURCE_VTBL_GET_CHUNK = 2,
    PACKET_SENDER_VTBL_SEND_TO_USER = 3,
};

constinit static NuMC3DS_Hook sender_hook{};

static int on_send_queued_chunk(void *player, const int *queued) {
    u32 packet[5];
    u32 stream[6];
    struct {
        u32 vtable;
        void *stream;
    } output;
    if (reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(player))[0x1f8u / 4u])(player) != queued[0]) {
        return 0;
    }
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_Entity_getLevel)(player);
    void *dimension = reinterpret_cast<void *(*)(void *, int)>(SEAM_Level_getDimension)(level, queued[0]);
    if (!dimension) {
        return 0;
    }
    void *source = static_cast<DimensionView *>(dimension)->player_chunk_source;
    void *chunk = reinterpret_cast<void *(*)(void *, const int *)>(
        (*static_cast<void ***>(source))[CHUNK_SOURCE_VTBL_GET_CHUNK])(source, queued + 1);
    if (!chunk) {
        return 0;
    }
    u32 started = network_performance_begin();
    zero(packet, sizeof(packet));
    packet[0] = SEAM_FullChunkDataPacket_vtable;
    reinterpret_cast<u8 *>(packet)[4] = 2;
    reinterpret_cast<u8 *>(packet)[5] = 1;
    cp(packet + 2, reinterpret_cast<u8 *>((static_cast<LevelChunkView *>(chunk))->position), 8u);
    packet[4] = SEAM_default_resource_handle;
    reinterpret_cast<void (*)(void *, void *, int)>(SEAM_BinaryStream_writeStringStorage)(stream, packet + 4, 0);
    output.vtable = SEAM_BinaryStream_IDataOutput_vtable;
    output.stream = stream;
    int result = chunk_network_write_subchunks(chunk, &output);
    if (result) {
        reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_serializeHeightmapAndBiomes)(chunk, &output);
        reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_serializeBiomeDirtyFlags)(chunk, &output);
        reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_serializeBlockExtraData)(chunk, &output);
        reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_serializeBlockEntities)(chunk, &output);
        void *sender = static_cast<PlayerView *>(player)->packet_sender;
        reinterpret_cast<void (*)(void *, const void *, void *)>(
            (*static_cast<void ***>(sender))[PACKET_SENDER_VTBL_SEND_TO_USER])(
            sender, static_cast<const PlayerView *>(player)->network_identifier, packet);
        ++static_cast<PlayerView *>(player)->chunks_sent;
    }
    DIAGNOSTIC_IF_ENABLED(
        NET_LOG_INFO, network_performance_record(NET_PERF_CHUNK, started, *reinterpret_cast<u32 *>(packet[4] - 4u)));
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(stream + 4);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(stream + 2);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(packet + 4);
    return result;
}

int server_chunk_sender_send(void *player, const int queued[3]) {
    return on_send_queued_chunk(player, queued);
}

int server_chunk_sender_install() {
    return hook_install_pair(&sender_hook, SEAM_ServerChunkSender_sendChunkData, on_send_queued_chunk, 0xE92D43F0u,
                             0xE1A04001u);
}
