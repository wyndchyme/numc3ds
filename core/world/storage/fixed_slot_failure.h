#ifndef NUMC3DS_FIXED_SLOT_FAILURE_H
#define NUMC3DS_FIXED_SLOT_FAILURE_H

int fixed_slot_chunk_load_result(void *source, const void *record, int loaded) asm("fixed_slot_chunk_load_result");
int fixed_slot_source_is_corrupt(const void *source) asm("fixed_slot_source_is_corrupt");
int fixed_slot_record_can_save(const void *database) asm("fixed_slot_record_can_save");
int fixed_slot_failure_install_hooks();

#endif
