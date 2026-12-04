#include <atomic>
#include "pack_chunk_queue.h"
#include "../pack_work.h"
#include "../../state.h"
#include "../../../diagnostics/progress_trace.h"

enum { WINDOW = 8, BUFFER_BUDGET = 2 * 1024 * 1024, RETRY_MS = 5000, TIMEOUT_MS = 15000 };

struct Chunk {
    u8 *bytes;
    u32 index, length, requested_at;
    int requested;
};
struct PackChunkQueue {
    PackWork writer;
    WtFsFile *file;
    Chunk chunks[WINDOW];
    u32 size, chunk_size, count, window, head, next, received, written, last_progress, last_report;
};
constinit static std::atomic<u32> reserved_bytes{};

static int reserve(u32 bytes) {
    u32 used = std::atomic_load(&reserved_bytes);
    do {
        if (bytes > BUFFER_BUDGET - used) {
            return 0;
        }
    } while (!std::atomic_compare_exchange_weak(&reserved_bytes, &used, used + bytes));
    return 1;
}

PackChunkQueue *pack_chunk_queue_begin(WtFsFile *file, u32 size, u32 chunk_size, u32 count, u32 now) {
    if (!file || !size || !chunk_size || chunk_size > 1024 * 1024 || count != (size - 1) / chunk_size + 1) {
        return nullptr;
    }
    PackChunkQueue *queue = static_cast<PackChunkQueue *>(s->host.heap_alloc(sizeof(*queue)));
    if (!queue) {
        return nullptr;
    }
    zero(queue, sizeof(*queue));
    queue->file = file;
    queue->size = size;
    queue->chunk_size = chunk_size;
    queue->count = count;
    queue->window = 512 * 1024 / chunk_size;
    if (!queue->window) {
        queue->window = 1;
    }
    if (queue->window > WINDOW) {
        queue->window = WINDOW;
    }
    queue->last_progress = queue->last_report = now;
    progress_trace("pack", "download-begin", "", size, chunk_size, queue->window);
    return queue;
}

int pack_chunk_queue_accept(PackChunkQueue *queue, u32 index, u64 offset, const void *bytes, u32 length) {
    if (!queue || index >= queue->count || offset != static_cast<u64>(index) * queue->chunk_size || !bytes) {
        return 0;
    }
    u32 expected = queue->size - static_cast<u32>(offset);
    if (expected > queue->chunk_size) {
        expected = queue->chunk_size;
    }
    if (length != expected) {
        return 0;
    }
    if (index < queue->head) {
        return 1;
    }
    if (index >= queue->next) {
        return 0;
    }
    Chunk *chunk = &queue->chunks[index % queue->window];
    if (!chunk->requested || chunk->index != index) {
        return 0;
    }
    if (chunk->bytes) {
        return 1;
    }
    chunk->bytes = static_cast<u8 *>(s->host.heap_alloc(length));
    if (!chunk->bytes) {
        return 0;
    }
    cp(chunk->bytes, bytes, length);
    queue->received += length;
    queue->last_progress = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    return 1;
}

static int write_chunk(void *context) {
    PackChunkQueue *queue = static_cast<PackChunkQueue *>(context);
    Chunk *chunk = &queue->chunks[queue->head % queue->window];
    u32 offset = chunk->index * queue->chunk_size;
    u32 written;
    if (!wt_fs_write_unflushed(queue->file, offset, chunk->bytes, chunk->length, &written) ||
        written != chunk->length) {
        return -1;
    }
    if (offset + chunk->length == queue->size) {
        if (!wt_fs_flush(queue->file)) {
            return -1;
        }
        wt_fs_close_file(queue->file);
    }
    return 1;
}

int pack_chunk_queue_step(PackChunkQueue *queue, u32 now, PackQueueRequestFn request, void *context) {
    if (!queue || !request) {
        return -1;
    }
    while (queue->head < queue->next) {
        Chunk *chunk = &queue->chunks[queue->head % queue->window];
        if (!chunk->bytes) {
            break;
        }
        int result = pack_work_poll(&queue->writer, write_chunk, queue);
        if (result < 0) {
            return -1;
        }
        if (!result) {
            break;
        }
        queue->written += chunk->length;
        std::atomic_fetch_sub(&reserved_bytes, chunk->length);
        s->host.heap_free(chunk->bytes);
        zero(chunk, sizeof(*chunk));
        queue->head++;
        queue->last_progress = now;
    }
    if (queue->head == queue->count) {
        progress_trace("pack", "download-complete", "", queue->received, queue->written, 1);
        return 1;
    }
    for (u32 index = queue->head; index < queue->next; index++) {
        Chunk *chunk = &queue->chunks[index % queue->window];
        if (!chunk->bytes && static_cast<u32>(now - chunk->requested_at) >= RETRY_MS) {
            chunk->requested_at = now;
            if (!request(context, index)) {
                return -1;
            }
        }
    }
    while (queue->next < queue->count && queue->next - queue->head < queue->window) {
        u32 index = queue->next;
        u32 length = queue->size - index * queue->chunk_size;
        if (length > queue->chunk_size) {
            length = queue->chunk_size;
        }
        if (!reserve(length)) {
            break;
        }
        Chunk *chunk = &queue->chunks[index % queue->window];
        chunk->index = index;
        chunk->length = length;
        chunk->requested_at = now;
        chunk->requested = 1;
        queue->next++;
        if (!request(context, index)) {
            return -1;
        }
    }
    if (queue->head == queue->next) {
        queue->last_progress = now;
    }
    if (static_cast<u32>(now - queue->last_report) >= 2000) {
        progress_trace("pack", "download", "", queue->received, queue->size, queue->head);
        queue->last_report = now;
    }
    if (static_cast<u32>(now - queue->last_progress) >= TIMEOUT_MS) {
        progress_trace("pack", "download-stalled", "", queue->received, queue->written, -1);
        return -1;
    }
    return 0;
}

u32 pack_chunk_queue_received(const PackChunkQueue *queue) {
    return queue ? queue->received : 0;
}

void pack_chunk_queue_close(PackChunkQueue *queue) {
    if (!queue) {
        return;
    }
    pack_work_close(&queue->writer);
    for (u32 index = 0; index < queue->window; index++) {
        Chunk *chunk = &queue->chunks[index];
        if (chunk->bytes) {
            s->host.heap_free(chunk->bytes);
        }
        if (chunk->requested) {
            std::atomic_fetch_sub(&reserved_bytes, chunk->length);
        }
    }
    s->host.heap_free(queue);
}
