#include "subchunk_relighter.h"
#include <cstddef>
#include "../../seams.h"
#include "level_chunk_storage.h"

struct RelighterSectionView {
    SubChunk *sections[48];
    unsigned char valid[48];
    unsigned char touched[48];
    int chunk_x;
    int chunk_z;
    unsigned int section_y;
    void *source;
};

static_assert(offsetof(RelighterSectionView, valid) == 0xC0, "MC3DS 1.9.19 relighter valid cells");
static_assert(offsetof(RelighterSectionView, touched) == 0xF0, "MC3DS 1.9.19 relighter touched cells");
static_assert(offsetof(RelighterSectionView, source) == 0x12C, "MC3DS 1.9.19 relighter source");

using GetChunkFn = void *(*)(void *, const int position[2]);

void subchunk_relighter_create_section(void *context, unsigned int x, unsigned int y, unsigned int z) {
    RelighterSectionView *relighter = static_cast<RelighterSectionView *>(context);
    int position[2] = {relighter->chunk_x + static_cast<int>(x) - 1, relighter->chunk_z + static_cast<int>(z) - 1};
    void *chunk = reinterpret_cast<GetChunkFn>(SEAM_GetLevelChunk)(relighter->source, position);
    unsigned int section = relighter->section_y + y - 1;
    if (!chunk || section >= 16u || !level_chunk_create_subchunk(chunk, section, 1)) {
        reinterpret_cast<void (*)()>(SEAM_Runtime_breakHandlerThunk)();
        return;
    }
    unsigned int count = level_chunk_subchunk_count(chunk);
    unsigned int cell = x * 16 + z * 4;
    for (unsigned int sibling = 0; sibling < 3; sibling++) {
        unsigned int index = relighter->section_y + sibling - 1;
        if (index < count) {
            relighter->sections[cell + sibling] = level_chunk_subchunk(chunk, index);
        }
    }
}
