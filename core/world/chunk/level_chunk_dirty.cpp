#include "game_views.h"
#include "level_chunk_dirty.h"
#include "../../seams.h"
#include "level_chunk_storage.h"
#include "../world_views.h"
#include "../../../diagnostics/world_save_decisions.h"

enum {
    CHUNK_DIRTY_STATE = 0x28,
    CHUNK_STATE_FINAL = 6,
};

/* Population writes suppress callbacks for finalized neighbors, their changed sections still need saving */
void level_chunk_touch_final_section(void *chunk, void *section) {
    if (static_cast<LevelChunkView *>(chunk)->state != CHUNK_STATE_FINAL || !section) {
        return;
    }
    /* publish the completed write before restoring dirty counters that an older save may clear */
    level_chunk_record_mutation(chunk);
    auto &counter = static_cast<SubChunkView *>(section)->dirty_ticks;
    counter.ticks = counter.ticks > 0 ? counter.ticks : 0;
    counter.last_change = counter.ticks;
}

void level_chunk_acknowledge_save(void *chunk) {
    /* check after clearing so a concurrent completed write either fails this check or dirties the chunk afterward */
    level_chunk_set_saved(chunk);
    if (!level_chunk_save_is_current(chunk)) {
        level_chunk_set_unsaved(chunk);
    }
}

void level_chunk_set_saved(void *chunk) {
    u32 count;
    DirtyTicksCounter *const *counters = level_chunk_dirty_counters(chunk, &count);
    for (u32 i = 0; i < count; i++) {
        counters[i]->ticks = static_cast<int>(0x80000000u);
        counters[i]->last_change = 0;
    }
}

void level_chunk_set_unsaved(void *chunk) asm("level_chunk_set_unsaved");
void level_chunk_set_unsaved(void *chunk) {
    level_chunk_record_mutation(chunk);
    save_decision_unsaved();
    u32 count;
    DirtyTicksCounter *const *counters = level_chunk_dirty_counters(chunk, &count);
    for (u32 i = 0; i < count; i++) {
        counters[i]->ticks = counters[i]->last_change = 0x7fffffff;
    }
}

void level_chunk_advance_dirty_ticks(void *chunk) asm("level_chunk_advance_dirty_ticks");
void level_chunk_advance_dirty_ticks(void *chunk) {
    u32 count;
    DirtyTicksCounter *const *counters = level_chunk_dirty_counters(chunk, &count);
    for (u32 i = 0; i < count; i++) {
        if (counters[i]->ticks != 0x7fffffff) {
            counters[i]->ticks = static_cast<int>(static_cast<u32>(counters[i]->ticks) + 1u);
        }
    }
}

int level_chunk_needs_saving(const void *chunk, int minimum_since_change, int maximum_dirty_ticks) {
    if (static_cast<u32>((static_cast<const LevelChunkView *>(chunk))->state) < CHUNK_STATE_FINAL ||
        *static_cast<const u8 *>(static_cast<const u8 *>(chunk) + CHUNK_DIRTY_STATE)) {
        return 0;
    }
    u32 count;
    DirtyTicksCounter *const *counters = level_chunk_dirty_counters(chunk, &count);
    for (u32 i = 0; i < count; i++) {
        const DirtyTicksCounter *counter = counters[i];
        int since_change = static_cast<int>(static_cast<u32>(counter->ticks) - static_cast<u32>(counter->last_change));
        if (since_change >= minimum_since_change || counter->ticks > maximum_dirty_ticks) {
            return 1;
        }
    }
    return 0;
}
