#include "small_block_cache.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../runtime/game_heap.h"

/* SDK heap has one address ordered free list, alloc scans it for best fit and free walks it for neighbors, so
   every call gets slower w/ more fragments. long sessions fragment into thousands of bits and everything slows down,
   spawning a group of mobs went ~120ms -> ~1s on old 3DS
   
   so freed small main heap blocks get kept here, binned by exact size, and reused for the next same size request
   SDK still thinks they're allocated so they never hit the free list. callers already hold the arena mutex */

enum : u32 {
    ARENA_SDK_HEAP = 24,
    HEAP_OPTIONS = 32,      /* bit 0: clear new blocks */
    HEAP_GROUP = 52,        /* group id stamped into new blocks */
    BLOCK_HEADER = 16,      /* +0 'UD', +2 flags (group, padding, direction), +4 payload size */
    USED_MAGIC = 0x5544,
    MAX_CACHED_SIZE = 256,
    BINS = MAX_CACHED_SIZE / 4 + 1,
    CACHE_LIMIT = 384 * 1024,
    FIT_SLACK = 16,         /* a cached block may be up to this many bytes larger than the request */
};

/* the game writes into some blocks after freeing them (harmless for the SDK, which keeps its links in the
   header), so cached blocks are tracked in side stacks and never store anything in their payload */
enum : u32 { BIN_DEPTH = 96 };

struct Bin {
    u32 count;
    void *blocks[BIN_DEPTH];
};

using SdkAllocFn = void *(*)(void *, u32, int);
using SdkFreeFn = void (*)(void *, void *);

constinit static NuMC3DS_Hook alloc_hook{}, free_hook{};
constinit static Bin bins[BINS]{};
constinit static u32 cached_bytes{};
constinit static u32 cache_hits{};

static u8 *main_heap() {
    u8 *arena = static_cast<u8 *>(reinterpret_cast<const GameHeapStateView *>(SEAM_GameHeap_state)->linear);
    return arena ? arena + ARENA_SDK_HEAP : nullptr;
}

static u8 *header(void *payload) {
    return static_cast<u8 *>(payload) - BLOCK_HEADER;
}

static void drain(void *heap) {
    for (Bin &bin : bins) {
        while (bin.count) {
            reinterpret_cast<SdkFreeFn>(free_hook.trampoline)(heap, bin.blocks[--bin.count]);
        }
    }
    cached_bytes = 0;
}

static void *take(u8 *heap, u32 size) {
    for (u32 index = size / 4; index <= (size + FIT_SLACK) / 4 && index < BINS; index++) {
        Bin &bin = bins[index];
        while (bin.count) {
            void *block = bin.blocks[--bin.count];
            cached_bytes -= index * 4;
            u8 *head = header(block);
            if (*reinterpret_cast<u16 *>(head) != USED_MAGIC || *reinterpret_cast<u32 *>(head + 4) != index * 4) {
                continue; /* no longer a used block of this size: drop it */
            }
            u16 *flags = reinterpret_cast<u16 *>(head + 2);
            *flags = static_cast<u16>((*flags & ~0xFFu) | (*reinterpret_cast<u16 *>(heap + HEAP_GROUP) & 0xFFu));
            if (*reinterpret_cast<u32 *>(heap + HEAP_OPTIONS) & 1u) {
                u32 *words = static_cast<u32 *>(block);
                for (u32 i = 0; i < index; i++) {
                    words[i] = 0;
                }
            }
            return block;
        }
    }
    return nullptr;
}

static void *allocate(void *heap, u32 size, int alignment) {
    u8 *main = main_heap();
    if (heap == main && alignment >= 0 && alignment <= 4 && size <= MAX_CACHED_SIZE) {
        void *block = take(main, size ? (size + 3) & ~3u : 4);
        if (block) {
            cache_hits++;
            return block;
        }
    }
    void *result = reinterpret_cast<SdkAllocFn>(alloc_hook.trampoline)(heap, size, alignment);
    if (!result && heap == main && cached_bytes) {
        drain(heap);
        result = reinterpret_cast<SdkAllocFn>(alloc_hook.trampoline)(heap, size, alignment);
    }
    return result;
}

static void release(void *heap, void *payload) {
    if (payload && heap == main_heap()) {
        u8 *head = header(payload);
        u32 size = *reinterpret_cast<u32 *>(head + 4);
        u16 flags = *reinterpret_cast<u16 *>(head + 2);
        if (*reinterpret_cast<u16 *>(head) == USED_MAGIC && size <= MAX_CACHED_SIZE && !(size & 3) &&
            !(flags & 0x7F00u) && cached_bytes + size <= CACHE_LIMIT) {
            Bin &bin = bins[size / 4];
            if (bin.count < BIN_DEPTH) {
                bin.blocks[bin.count++] = payload;
                cached_bytes += size;
                return;
            }
        }
    }
    reinterpret_cast<SdkFreeFn>(free_hook.trampoline)(heap, payload);
}

SmallBlockCacheStats small_block_cache_take_stats() {
    SmallBlockCacheStats taken = {cache_hits, cached_bytes};
    cache_hits = 0;
    return taken;
}

int small_block_cache_install() {
    int result = hook_install_layer_pair(&alloc_hook, SEAM_SdkHeap_allocate, allocate, 0xE92D4FF8u, 0xE3510000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&free_hook, SEAM_SdkHeap_free, release, 0xE2411010u, 0xE2803024u);
}
