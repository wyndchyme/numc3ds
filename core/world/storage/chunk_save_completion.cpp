#include "chunk_save_completion.h"
#include "../chunk/level_chunk_dirty.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "rt.h"

enum { DISCARDED_TREE_OFFSET = 0x74 };

struct DiscardedChunkNode {
    u8 reserved[0x18];
    void *chunk;
};

static_assert(offsetof(DiscardedChunkNode, chunk) == 0x18, "DiscardedChunkNode.chunk");

static void finish_discarded_save(void *result, void *tree, DiscardedChunkNode **first,
                                  DiscardedChunkNode **last) {
    void *retry = nullptr;
    /* the range contains the discarded chunk at the completed save's position */
    if (*first != *last && (*first)->chunk && level_chunk_needs_saving((*first)->chunk, 0, 0)) {
        retry = (*first)->chunk;
        (*first)->chunk = nullptr;
    }

    using EraseRange = void (*)(void *, void *, DiscardedChunkNode **, DiscardedChunkNode **);
    reinterpret_cast<EraseRange>(SEAM_FixedSlotChunkStorage_eraseDiscardedRange)(result, tree, first, last);
    if (retry) {
        using AcquireDiscarded = void (*)(void *, void **);
        auto *storage = static_cast<u8 *>(tree) - DISCARDED_TREE_OFFSET;
        reinterpret_cast<AcquireDiscarded>(SEAM_FixedSlotChunkStorage_acquireDiscarded)(storage, &retry);
    }
}

int chunk_save_completion_install() {
    return hook_manager_patch_call(SEAM_FixedSlotChunkStorage_discardedEraseCall, 0xEB0D278Fu,
                                   reinterpret_cast<u32>(finish_discarded_save));
}
