#include "../../world/world_views.h"
#include "game_views.h"

#include "chunk_network_codec.h"
#include "../../world/extended_chunk_storage.h"
#include "../../seams.h"
#include "../../rt.h"

enum {
    DATA_OUTPUT_VTBL_WRITE_BYTE = 6,
    DATA_STREAM_VTBL_TRANSFER_BYTES = 10,
};

using ReadBytesFn = u32 (*)(void *, void *, u32);
using WriteByteFn = void (*)(void *, u32);
using WriteBytesFn = void (*)(void *, const void *, u32);

static constexpr u8 empty_subchunk[4096] = {};

int chunk_network_write_subchunks(void *chunk, void *output) {
    WriteByteFn write_byte = (*static_cast<WriteByteFn **>(output))[DATA_OUTPUT_VTBL_WRITE_BYTE];
    WriteBytesFn write_bytes = (*static_cast<WriteBytesFn **>(output))[DATA_STREAM_VTBL_TRANSFER_BYTES];
    u32 count = static_cast<LevelChunkView *>(chunk)->native_section_count;
    u8 lighting[4096];
    if (count > 8u) {
        return 0;
    }
    for (u32 i = 8; i < 16; i++) {
        if (extended_chunk_get_subchunk(chunk, i)) {
            count = i + 1;
        }
    }
    write_byte(output, count);
    for (u32 i = 0; i < count; i++) {
        const u8 *sub = extended_chunk_get_subchunk(chunk, i);
        const u8 *light = sub ? reinterpret_cast<const SubChunkView *>(sub)->light : nullptr;
        write_byte(output, 0);
        write_bytes(output, sub ? sub : empty_subchunk, 4096u);
        write_bytes(output, sub ? sub + 4096u : empty_subchunk, 2048u);
        /* Bedrock SubChunk::legacySerializeLighting packs pairs of native
           brightness bytes into separate sky and block nibble arrays */
        for (u32 j = 0; j < 2048; j++) {
            u8 a = light ? light[j * 2u] : 0;
            u8 b = light ? light[j * 2u + 1u] : 0;
            lighting[j] = (a >> 4) | (b & 0xf0u);
            lighting[j + 2048u] = (a & 0x0fu) | (b << 4);
        }
        write_bytes(output, lighting, 2048u);
        write_bytes(output, lighting + 2048u, 2048u);
    }
    return 1;
}

int chunk_network_read_subchunk(void *chunk, u32 index, void *input) {
    ReadBytesFn read_bytes = (*static_cast<ReadBytesFn **>(input))[DATA_STREAM_VTBL_TRANSFER_BYTES];
    u8 lighting[4096];
    u8 *sub = nullptr;
    u8 version;
    if (!read_bytes(input, &version, 1) || version != 0) {
        return 0;
    }
    if (index < 8u) {
        reinterpret_cast<void (*)(void *, u32, int)>(SEAM_LevelChunk_newSubChunk)(chunk, index, 0);
        sub = extended_chunk_get_subchunk(chunk, index);
    } else if (index < 16u) {
        sub = extended_chunk_get_or_create_subchunk(chunk, index);
    }
    if (!sub) {
        return 0;
    }
    if (!read_bytes(input, sub, 4096u) || !read_bytes(input, sub + 4096u, 2048u) ||
        !read_bytes(input, lighting, 2048u) || !read_bytes(input, lighting + 2048u, 2048u)) {
        return 0;
    }
    u8 *light = reinterpret_cast<SubChunkView *>(sub)->light;
    if (!light) {
        light = reinterpret_cast<u8 *(*)(u32)>(SEAM_SubChunkBrightnessStorage_allocChecked)(4096u);
        if (light) {
            reinterpret_cast<SubChunkView *>(sub)->light = light;
        }
    }
    if (!light) {
        return 0;
    }
    for (u32 i = 0; i < 2048; i++) {
        u8 sky = lighting[i];
        u8 block = lighting[i + 2048u];
        light[i * 2u] = ((sky & 0x0fu) << 4) | (block & 0x0fu);
        light[i * 2u + 1u] = (sky & 0xf0u) | ((block >> 4) & 0x0fu);
    }
    return 1;
}
