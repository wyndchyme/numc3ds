#ifndef NUMC3DS_PACK_CHUNK_QUEUE_H
#define NUMC3DS_PACK_CHUNK_QUEUE_H
#include "../../world_transfer/world_transfer_fs.h"

struct PackChunkQueue;
using PackQueueRequestFn = int (*)(void *, u32);
PackChunkQueue *pack_chunk_queue_begin(WtFsFile *file, u32 size, u32 chunk_size, u32 count, u32 now);
int pack_chunk_queue_accept(PackChunkQueue *queue, u32 index, u64 offset, const void *bytes, u32 length);
int pack_chunk_queue_step(PackChunkQueue *queue, u32 now, PackQueueRequestFn request, void *context);
u32 pack_chunk_queue_received(const PackChunkQueue *queue);
void pack_chunk_queue_close(PackChunkQueue *queue);
#endif
