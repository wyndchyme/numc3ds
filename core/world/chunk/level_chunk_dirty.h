#ifndef NUMC3DS_LEVEL_CHUNK_DIRTY_H
#define NUMC3DS_LEVEL_CHUNK_DIRTY_H

void level_chunk_set_saved(void *chunk);
void level_chunk_acknowledge_save(void *chunk);
void level_chunk_touch_final_section(void *chunk, void *section);
void level_chunk_set_unsaved(void *chunk) asm("level_chunk_set_unsaved");
void level_chunk_advance_dirty_ticks(void *chunk) asm("level_chunk_advance_dirty_ticks");
int level_chunk_needs_saving(const void *chunk, int minimum_since_change, int maximum_dirty_ticks);
int level_chunk_dirty_install_hooks();

#endif
