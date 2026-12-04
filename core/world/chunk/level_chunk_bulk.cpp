#include "level_chunk_bulk.h"
#include "../../seams.h"
#include "level_chunk_storage.h"

using FastMemcpyFn = void *(*)(void *, const void *, unsigned int);

static unsigned int highest_nonzero(const unsigned char *plane, unsigned int stride) {
    unsigned int highest = 0;
    for (unsigned int column = 0; column < 256; column++) {
        for (unsigned int y = stride - 1; y > highest; y--) {
            if (plane[y]) {
                highest = y;
            }
        }
        plane += stride;
    }
    return highest;
}

static void install_plane(void *chunk, const unsigned char *plane, unsigned int stride, unsigned int section_bytes,
                          unsigned int section_offset) {
    unsigned int highest = highest_nonzero(plane, stride);
    if (!highest) {
        return;
    }
    unsigned int shift = section_bytes == 16 ? 4u : 3u;
    if (!level_chunk_create_subchunk(chunk, highest >> shift, 0)) {
        reinterpret_cast<void (*)()>(SEAM_Runtime_breakHandlerThunk)();
        return;
    }
    unsigned int count = level_chunk_subchunk_count(chunk);
    SubChunk *const *sections = level_chunk_subchunks(chunk);
    for (unsigned int section = 0; section < count; section++) {
        unsigned char *destination = reinterpret_cast<unsigned char *>(sections[section]) + section_offset;
        const unsigned char *source = plane + section * section_bytes;
        for (unsigned int column = 0; column < 256; column++) {
            reinterpret_cast<FastMemcpyFn>(SEAM_gstd_fastMemcpy)(destination, source, section_bytes);
            destination += section_bytes;
            source += stride;
        }
    }
}

void level_chunk_set_all_block_ids(void *chunk, const unsigned char *begin, const unsigned char *, int height) {
    install_plane(chunk, begin, static_cast<unsigned int>(height), 16, 0);
}

void level_chunk_set_all_block_data(void *chunk, const unsigned char *begin, const unsigned char *, int height) {
    install_plane(chunk, begin, static_cast<unsigned int>(height / 2), 8, 0x1000);
}
