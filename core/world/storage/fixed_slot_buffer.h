#ifndef NUMC3DS_FIXED_SLOT_BUFFER_H
#define NUMC3DS_FIXED_SLOT_BUFFER_H
#include <3ds/types.h>

int fixed_slot_record_location(u32 sectors, u32 block, u32 *size, u32 *offset);
/* the caller holds the database lock, writes use capacity, reads use written bytes */
u8 *fixed_slot_cached_buffer(void *database, u32 offset, u32 size, int writing);

#endif
