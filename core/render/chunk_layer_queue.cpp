#include "chunk_layer_queue.h"
#include <cstddef>
#include "../hook_manager.h"
#include "../state.h"

enum {
    LAYERS = 10,
    SECTION_BLOCKS = 4096,
    POSITION_MASK = 4095,
    REPEAT_SHIFT = 12,
    MAX_REPEAT = 16,
    CURSOR_REPEAT_BITS = 4,
    CURSOR_REPEAT_MASK = 15
};

struct LayerQueue {
    unsigned count;
    unsigned vertices;
    int origin[3];
    int current[3];
    unsigned stored;
    unsigned padding[7];
    unsigned short positions[SECTION_BLOCKS];
};

struct QueueCursor {
    /* native cursors compare opaque words, keep the run and repeat in that
       word so independent cursors need no shared decoding state */
    unsigned index;
    LayerQueue *queue;
};

static_assert(sizeof(LayerQueue) == 0x2040, "Native queue stride adapters");
static_assert(offsetof(LayerQueue, positions) == 0x40, "Packed queue header");

constinit static NuMC3DS_Hook allocation_hook{}, extra_hook{}, additional_hook{}, primary_hook{}, layer_hook{},
    reset_stride_hook{};
constinit static NuMC3DS_Hook append_hook{}, empty_hook{}, clear_hook{}, end_hook{}, current_hook{}, vertices_hook{};
constinit static NuMC3DS_Hook advance_hook{};

unsigned chunk_layer_queue_count(const void *builder, unsigned layer) {
    const LayerQueue *queues =
        *reinterpret_cast<const LayerQueue *const *>(static_cast<const unsigned char *>(builder) + 0x28);
    return queues && layer < LAYERS ? queues[layer].count : 0;
}

[[gnu::used, gnu::noinline]] static void *allocate_queues() asm("allocate_queues");
[[gnu::used, gnu::noinline]] static void *allocate_queues() {
    LayerQueue *queues = static_cast<LayerQueue *>(s->host.heap_alloc(LAYERS * sizeof(*queues)));
    if (queues) {
        for (unsigned i = 0; i < LAYERS; i++) {
            queues[i].count = 0;
            queues[i].vertices = 0;
            queues[i].stored = 0;
        }
    }
    return queues;
}

static void append_position(LayerQueue *queue, const int *position) {
    unsigned count = queue->count;
    if (!count) {
        for (unsigned axis = 0; axis < 3; axis++) {
            queue->origin[axis] = position[axis] & ~15;
        }
    }
    unsigned packed = (static_cast<unsigned>(position[0]) & 15u) | ((static_cast<unsigned>(position[1]) & 15u) << 4) |
                      ((static_cast<unsigned>(position[2]) & 15u) << 8);
    unsigned stored = queue->stored;
    /* each cell's extra, additional and primary appends are consecutive in a
       layer, one run per cell preserves their order and multiplicity */
    if (stored && (queue->positions[stored - 1] & POSITION_MASK) == packed &&
        queue->positions[stored - 1] >> REPEAT_SHIFT < MAX_REPEAT - 1) {
        queue->positions[stored - 1] += 1u << REPEAT_SHIFT;
    } else {
        if (stored == SECTION_BLOCKS) {
            return;
        }
        queue->positions[stored] = static_cast<unsigned short>(packed);
        queue->stored = stored + 1;
    }
    queue->count = count + 1;
}

static int is_empty(const LayerQueue *queue) {
    return queue->count == 0;
}

static void clear_queue(LayerQueue *queue) {
    queue->count = 0;
    queue->vertices = 0;
    queue->stored = 0;
}

static QueueCursor *end_cursor(QueueCursor *cursor, LayerQueue *queue) {
    *cursor = (QueueCursor){queue->stored << CURSOR_REPEAT_BITS, queue};
    return cursor;
}

static const int *current_position(const QueueCursor *cursor) {
    LayerQueue *queue = cursor->queue;
    unsigned position = queue->positions[cursor->index >> CURSOR_REPEAT_BITS] & POSITION_MASK;
    for (unsigned axis = 0; axis < 3; axis++) {
        queue->current[axis] = queue->origin[axis] + static_cast<int>((position >> (axis * 4)) & 15u);
    }
    return queue->current;
}

static void advance_cursor(QueueCursor *cursor) {
    unsigned index = cursor->index;
    unsigned last_repeat = cursor->queue->positions[index >> CURSOR_REPEAT_BITS] >> REPEAT_SHIFT;
    cursor->index = (index & CURSOR_REPEAT_MASK) < last_repeat
                        ? index + 1
                        : (index + MAX_REPEAT) & ~static_cast<unsigned>(CURSOR_REPEAT_MASK);
}

static void set_vertices(LayerQueue *queue, unsigned vertices) {
    queue->vertices = vertices;
}

/* native callers multiply these intermediates by eight. 0x408 * 8 includes
   the repeat-counted positions and decoded cursor record */
#define STRIDE_ADAPTER(name, code, resume)                         \
    [[gnu::naked]] static void name() {                        \
        __asm__ volatile(code "\nldr pc, =%c0\n" : : "i"(resume)); \
    }

STRIDE_ADAPTER(extra_stride, "add r0, r0, r0, lsl #7\nlsl r0, r0, #3", SEAM_ChunkLayerQueue_extraStrideResume)
STRIDE_ADAPTER(additional_stride, "add r1, r4, r4, lsl #7\nlsl r1, r1, #3", SEAM_ChunkLayerQueue_additionalStrideResume)
STRIDE_ADAPTER(primary_stride, "add r1, r8, r8, lsl #7\nlsl r1, r1, #3", SEAM_ChunkLayerQueue_primaryStrideResume)
STRIDE_ADAPTER(layer_stride, "add r6, r5, r5, lsl #7\nlsl r6, r6, #3", SEAM_ChunkLayerQueue_layerStrideResume)
STRIDE_ADAPTER(reset_stride, "add r1, r5, r5, lsl #7\nlsl r1, r1, #3", SEAM_ChunkLayerQueue_resetStrideResume)

[[gnu::naked]] static void allocate_layer_queues() {
    __asm__ volatile("bl allocate_queues\nldr pc, =%c0\n" : : "i"(SEAM_ChunkLayerQueue_allocationResume));
}

int chunk_layer_queue_install() {
    static const struct {
        NuMC3DS_Hook *hook;
        unsigned target;
        void *replacement;
        unsigned first, second;
    } hooks[] = {
        {&allocation_hook, SEAM_ChunkLayerQueue_allocationHook, reinterpret_cast<void *>(allocate_layer_queues),
         0xE59F1034u, 0xE59F0038u},
        {&extra_hook, SEAM_ChunkLayerQueue_extraStrideHook, reinterpret_cast<void *>(extra_stride), 0xE0802580u,
         0xE0820600u},
        {&additional_hook, SEAM_ChunkLayerQueue_additionalStrideHook, reinterpret_cast<void *>(additional_stride),
         0xE0841584u, 0xE0811604u},
        {&primary_hook, SEAM_ChunkLayerQueue_primaryStrideHook, reinterpret_cast<void *>(primary_stride), 0xE0881588u,
         0xE0811608u},
        {&layer_hook, SEAM_ChunkLayerQueue_layerStrideHook, reinterpret_cast<void *>(layer_stride), 0xE0850585u,
         0xE0806605u},
        {&reset_stride_hook, SEAM_ChunkLayerQueue_resetStrideHook, reinterpret_cast<void *>(reset_stride), 0xE0851585u,
         0xE0811605u},
        {&append_hook, SEAM_ChunkLayerQueue_append, reinterpret_cast<void *>(append_position), 0xE2802903u,
         0xE5923000u},
        {&empty_hook, SEAM_ChunkLayerQueue_isEmpty, reinterpret_cast<void *>(is_empty), 0xE2800903u, 0xE5900000u},
        {&clear_hook, SEAM_ChunkLayerQueue_clear, reinterpret_cast<void *>(clear_queue), 0xE2800903u, 0xE3A01000u},
        {&end_hook, SEAM_ChunkLayerQueue_endCursor, reinterpret_cast<void *>(end_cursor), 0xE3A02903u, 0xE7922001u},
        {&current_hook, SEAM_ChunkLayerQueue_current, reinterpret_cast<void *>(current_position), 0xE5901000u,
         0xE5900004u},
        {&advance_hook, SEAM_ChunkLayerQueue_advanceCursor, reinterpret_cast<void *>(advance_cursor), 0xE5901000u,
         0xE2811001u},
        {&vertices_hook, SEAM_ChunkLayerQueue_setVertices, reinterpret_cast<void *>(set_vertices), 0xE2800903u,
         0xE5801004u},
    };
    for (unsigned i = 0; i < sizeof(hooks) / sizeof(hooks[0]); i++) {
        int result =
            hook_install_pair(hooks[i].hook, hooks[i].target, hooks[i].replacement, hooks[i].first, hooks[i].second);
        if (result) {
            return result;
        }
    }
    return 0;
}
