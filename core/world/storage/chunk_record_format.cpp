#include "game_views.h"
#include "chunk_record_format.h"
#include "../../seams.h"

enum {
    DATA_INPUT_VTBL_READ_INT = 8,
    DATA_INPUT_VTBL_READ_SHORT = 7,
};

using ReadIntFn = int (*)(void *);
using ReadShortFn = unsigned short (*)(void *);
using FindOrInsertFn = unsigned short *(*)(void *, const unsigned int *);

unsigned int chunk_record_decode_extra_data_key(unsigned int key,
                                                unsigned int record_version) asm("chunk_record_decode_extra_data_key");
unsigned int chunk_record_decode_extra_data_key(unsigned int key, unsigned int record_version) {
    if (record_version <= CHUNK_RECORD_LEGACY_EXTRA_DATA) {
        return ((key & ~127u) << 1) | (key & 127u);
    }
    return key;
}

void chunk_record_read_legacy_extra_data(void *chunk, void *input) {
    void **vtable = *static_cast<void ***>(input);
    int count = reinterpret_cast<ReadIntFn>(vtable[DATA_INPUT_VTBL_READ_INT])(input);
    for (int i = 0; i < count; i++) {
        vtable = *static_cast<void ***>(input);
        unsigned int key = reinterpret_cast<ReadIntFn>(vtable[DATA_INPUT_VTBL_READ_INT])(input);
        key = chunk_record_decode_extra_data_key(key, CHUNK_RECORD_LEGACY_EXTRA_DATA);
        vtable = *static_cast<void ***>(input);
        unsigned short value = reinterpret_cast<ReadShortFn>(vtable[DATA_INPUT_VTBL_READ_SHORT])(input);
        unsigned short *entry = reinterpret_cast<FindOrInsertFn>(SEAM_LevelChunk_blockExtraDataMap_findOrInsert)(
            static_cast<unsigned char *>((static_cast<LevelChunkView *>(chunk))->extra_data), &key);
        *entry = value;
    }
}
