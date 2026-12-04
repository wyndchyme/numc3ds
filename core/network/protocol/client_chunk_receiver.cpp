#include "network/protocol/native_packet_views.h"
#include "network/network_views.h"
#include "world/world_views.h"
#include "game_views.h"
#include "client_chunk_receiver.h"
#include "chunk_network_codec.h"
#include "chunk_packet_validation.h"
#include "chunk_packet_sections.h"
#include "../../world/extended_chunk_storage.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../rt.h"
#include "../../../diagnostics/world_join_trace.h"

constinit static NuMC3DS_Hook receiver_hook{};

struct ChunkBinaryStream {
    u32 vtable, offset;
    NativeGstdString storage;
    NativeGstdString *source;
};

static_assert(sizeof(ChunkBinaryStream) == 16, "ReadOnlyBinaryStream layout");
static_assert(offsetof(ChunkBinaryStream, offset) == 4, "ReadOnlyBinaryStream cursor");

static void apply_full_chunk(void *handler, void *, void *packet) {
    void *client = static_cast<ClientNetworkHandlerView *>(handler)->client;
    ChunkBinaryStream stream;
    struct {
        u32 vtable;
        void *stream;
    } input;
    if (!static_cast<ClientNetworkHandlerView *>(handler)->connected || !client) {
        return;
    }
    void *player;
    player = static_cast<ClientInstanceView *>(client)->player;
    if (!player) {
        return;
    }
    void *region;
    region = static_cast<EntityView *>(player)->region;
    void *dimension;
    dimension = static_cast<BlockSourceView *>(region)->dimension;
    reinterpret_cast<void (*)(void *, const void *, int)>(SEAM_ReadOnlyBinaryStream_getStringStorage)(
        &stream, reinterpret_cast<u8 *>(&static_cast<NativeFullChunkPacketView *>(packet)->data), 1);
    const u8 *data = reinterpret_cast<const u8 *>(stream.storage.handle);
    {
        if (!data || !chunk_packet_validate(data, reinterpret_cast<const u32 *>(data)[-1])) {
            goto cleanup;
        }
        void *chunk = reinterpret_cast<void *(*)(void *, const void *)>(SEAM_NetworkChunkSource_getIncomingChunk)(
            static_cast<DimensionView *>(dimension)->network_chunk_source,
            reinterpret_cast<u8 *>((static_cast<NativeFullChunkPacketView *>(packet))->position));
        if (!chunk) {
            goto cleanup;
        }
        input.vtable = SEAM_ReadOnlyBinaryStream_IDataInput_vtable;
        input.stream = &stream;
        u32 wire_count = reinterpret_cast<u32 (*)(void *)>(SEAM_ReadOnlyBinaryStream_getByte)(&stream);
        u32 count = wire_count;
        if (*reinterpret_cast<const u8 *>(SEAM_FullBlock_outOfRangeId) ==
                *reinterpret_cast<const u8 *>(SEAM_BlockID_air) &&
            !*reinterpret_cast<const u8 *>(SEAM_FullBlock_outOfRangeData)) {
            count = chunk_packet_retained_sections(data, static_cast<LevelChunkView *>(chunk)->default_sky_light,
                                                   static_cast<LevelChunkView *>(chunk)->default_block_light);
        }
        world_join_trace_chunk_sections(wire_count, count);
        if (count <= 16u) {
            for (u32 i = 0; i < count; i++) {
                if (!chunk_network_read_subchunk(chunk, i, &input)) {
                    goto cleanup;
                }
            }
            stream.offset += (wire_count - count) * NETWORK_SECTION_BYTES;
            for (u32 i = count; i < 16; i++) {
                void *sub = extended_chunk_get_subchunk(chunk, i);
                if (sub) {
                    reinterpret_cast<void (*)(void *, int, int)>(SEAM_SubChunk_reset)(
                        sub, static_cast<DimensionView *>(dimension)->skylight_mode == 0, 0);
                }
            }
            reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_deserializeHeightmapAndBiomes)(chunk, &input);
            reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_deserializeBiomeDirtyFlags)(chunk, &input);
            reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_deserializeBlockExtraData)(chunk, &input);
            reinterpret_cast<void (*)(void *, void *)>(SEAM_LevelChunk_deserializeBlockEntities)(chunk, &input);
            reinterpret_cast<void (*)(void *, int)>(SEAM_LevelChunk_recomputeHeightMap)(chunk, 0);
            static_cast<LevelChunkView *>(chunk)->incoming_state = 0;
            if (reinterpret_cast<int (*)(void *, int, int)>(SEAM_LevelChunk_tryChangeState)(chunk, 0, 6)) {
                reinterpret_cast<void (*)(void *, int)>(SEAM_LevelChunk_setFinalized)(chunk, 2);
            } else {
                reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_BlockSource_fireAreaChanged)(
                    region, reinterpret_cast<u8 *>((static_cast<LevelChunkView *>(chunk))->minimum),
                    reinterpret_cast<u8 *>((static_cast<LevelChunkView *>(chunk))->maximum));
            }
        }
    }
cleanup:
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&stream.storage);
}

static void on_full_chunk(void *handler, void *identifier, void *packet) {
    int log_chunk = world_join_trace_chunk_begin(packet);
    apply_full_chunk(handler, identifier, packet);
    world_join_trace_chunk_end(log_chunk);
}

int client_chunk_receiver_install() {
    return hook_install_pair(&receiver_hook, SEAM_ClientNetworkHandler_handleFullChunkDataPacket, on_full_chunk,
                             0xE92D4FF0u, 0xE1A04000u);
}
