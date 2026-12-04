#include "heap_first_fit.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../runtime/game_heap.h"
#include "../../network/platform/network_clock.h"
#include "../../state.h"
#include "../../util/string_util.h"

/* SDK heap does first fit or best fit based on bit 0 of the mode word (set = best), rewritten by the game's
   allocator per call. best fit walks the whole free list every alloc, long sessions have thousands of tiny fragments
   and everything crawls (old 3DS survival went ~30 -> ~10fps then stalled for seconds)
   small main heap allocs (the frequent fragmenting ones) use first fit instead. ownership + layout unchanged, SDK
   still splits/coalesces/locks like before
   
   hook also counts allocs + time for the SD log heap-census line */

#ifndef NUMC3DS_HEAP_FIRST_FIT
#define NUMC3DS_HEAP_FIRST_FIT 0 /* 1: small blocks first-fit (more fragments in a 3-minute flight, not adopted) */
#endif

enum : u32 {
    ARENA_SDK_HEAP = 24,
    HEAP_MODE = 54, /* bit 0: best fit */
    FIRST_FIT_MAX = 512,
};

using SdkAllocFn = void *(*)(void *, u32, int);
using SdkFreeFn = void (*)(void *, void *);

/* live main-heap blocks of at least BIG_BLOCK bytes, with the first caller outside the allocators */
enum : u32 { BIG_BLOCK = 64 * 1024, BIG_SLOTS = 192, STACK_SCAN_WORDS = 384 };

struct BigBlock {
    void *payload;
    u32 size, caller;
};

constinit static NuMC3DS_Hook alloc_hook{}, free_hook{};
constinit static BigBlock big_blocks[BIG_SLOTS]{};

static int is_call_return(u32 address) {
    if (address & 3u) {
        return 0;
    }
    u32 base = s->host.module_base;
    if (address >= base + 4 && address < base + s->host.module_size) {
        u32 word = *reinterpret_cast<const u32 *>(address - 4);
        return (word >> 24) == 0xEBu || (word & 0x0FFFFFF0u) == 0x012FFF30u;
    }
    /* game text, minus the SDK heap, operator new and string growth helpers */
    if (address < 0x00126000u || address >= 0x00918000u || (address >= 0x002FE000u && address < 0x00302000u)) {
        return 0;
    }
    u32 word = *reinterpret_cast<const u32 *>(address - 4);
    return (((word >> 24) & 0xFu) == 0xBu && (word >> 28) != 0xFu) || (word & 0x0FFFFFF0u) == 0x012FFF30u;
}

[[gnu::noinline]] static u32 find_caller() {
    const u32 *stack = static_cast<const u32 *>(__builtin_frame_address(0));
    int past_allocator = 0; /* skip our own hook frames until the game's allocator (0x10B000-0x126000) */
    for (u32 i = 0; i < STACK_SCAN_WORDS; i++) {
        if (stack[i] >= 0x0010B000u && stack[i] < 0x00126000u && !(stack[i] & 3u)) {
            past_allocator = 1;
            continue;
        }
        if (past_allocator && is_call_return(stack[i])) {
            u32 base = s->host.module_base;
            return stack[i] >= base ? 0x80000000u | (stack[i] - base) : stack[i];
        }
    }
    return 0;
}

static void track_big(void *payload, u32 size) {
    for (BigBlock &block : big_blocks) {
        if (!block.payload) {
            block = {payload, size, find_caller()};
            return;
        }
    }
}

static void forget_big(void *payload) {
    for (BigBlock &block : big_blocks) {
        if (block.payload == payload) {
            block = {};
            return;
        }
    }
}
constinit static HeapAllocationStats stats{};

static u8 *main_heap() {
    u8 *arena = static_cast<u8 *>(reinterpret_cast<const GameHeapStateView *>(SEAM_GameHeap_state)->linear);
    return arena ? arena + ARENA_SDK_HEAP : nullptr;
}

static void *allocate(void *heap, u32 size, int alignment) {
    if (heap != main_heap()) {
        return reinterpret_cast<SdkAllocFn>(alloc_hook.trampoline)(heap, size, alignment);
    }
#if NUMC3DS_HEAP_FIRST_FIT
    /* large requests keep the game's mode: chunk building needs big contiguous blocks, and first-fit for those
       left the loading screen waiting for memory forever */
    if (size <= FIRST_FIT_MAX) {
        *reinterpret_cast<u16 *>(static_cast<u8 *>(heap) + HEAP_MODE) &= static_cast<u16>(~1u);
    }
#endif
    u32 started = network_clock_ticks();
    void *result = reinterpret_cast<SdkAllocFn>(alloc_hook.trampoline)(heap, size, alignment);
    stats.ticks += network_clock_ticks() - started;
    stats.calls++;
    if (result && size >= BIG_BLOCK) {
        track_big(result, size);
    }
    return result;
}

static void release(void *heap, void *payload) {
    if (payload && heap == main_heap()) {
        forget_big(payload);
    }
    reinterpret_cast<SdkFreeFn>(free_hook.trampoline)(heap, payload);
}

/* used blocks of the main heap by size, then the largest tracked blocks: "used=<n>:<KB> ... big=<KB>@<caller>" */
enum : u32 { USED_HEAD = ARENA_SDK_HEAP + 44, BLOCK_SIZE = 4, BLOCK_NEXT = 12, ARENA_MUTEX = 0x58 };

void heap_first_fit_describe(char *line, unsigned capacity, unsigned *length) {
    u8 *arena = static_cast<u8 *>(reinterpret_cast<const GameHeapStateView *>(SEAM_GameHeap_state)->linear);
    if (!arena) {
        return;
    }
    static const u32 limits[] = {256, 4096, 65536, 1048576, 0xFFFFFFFFu};
    u32 counts[5]{}, bytes[5]{}, huge[6]{}, huge_count = 0;
    void *mutex = arena + ARENA_MUTEX;
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_lock)(mutex);
    u32 visited = 0;
    for (const u8 *node = *reinterpret_cast<const u8 *const *>(arena + USED_HEAD); node && visited < 200000;
         node = *reinterpret_cast<const u8 *const *>(node + BLOCK_NEXT), visited++) {
        u32 size = *reinterpret_cast<const u32 *>(node + BLOCK_SIZE);
        u32 bucket = 0;
        while (size >= limits[bucket]) {
            bucket++;
        }
        counts[bucket]++;
        bytes[bucket] += size;
        if (bucket == 4 && huge_count < 6) {
            huge[huge_count++] = size;
        }
    }
    /* tracked blocks (>= 64 KB) grouped by caller, largest totals first */
    struct CallerTotal {
        u32 caller, bytes, count;
    } callers[16]{};
    u32 caller_count = 0;
    for (const BigBlock &block : big_blocks) {
        if (!block.payload) {
            continue;
        }
        u32 i = 0;
        while (i < caller_count && callers[i].caller != block.caller) {
            i++;
        }
        if (i == caller_count) {
            if (caller_count == 16) {
                continue;
            }
            callers[caller_count++] = {block.caller, 0, 0};
        }
        callers[i].bytes += block.size;
        callers[i].count++;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_unlock)(mutex);
    static const char *const names[] = {" used<256=", " used<4k=", " used<64k=", " used<1m=", " used>=1m="};
    for (u32 i = 0; i < 5; i++) {
        append(line, capacity, length, names[i]);
        append_int(line, capacity, length, static_cast<int>(counts[i]));
        append(line, capacity, length, ":");
        append_int(line, capacity, length, static_cast<int>(bytes[i] >> 10));
        append(line, capacity, length, "k");
    }
    for (u32 i = 0; i < huge_count; i++) {
        append(line, capacity, length, i ? "," : " huge=");
        append_int(line, capacity, length, static_cast<int>(huge[i] >> 10));
        append(line, capacity, length, "k");
    }
    for (u32 n = 0; n < 8 && caller_count; n++) {
        u32 best = 0;
        for (u32 i = 1; i < caller_count; i++) {
            if (callers[i].bytes > callers[best].bytes) {
                best = i;
            }
        }
        char digits[10];
        u32 value = callers[best].caller & 0x7FFFFFFFu;
        for (int i = 7; i >= 0; i--) {
            digits[i] = "0123456789abcdef"[value & 15];
            value >>= 4;
        }
        digits[8] = 0;
        append(line, capacity, length, " by=");
        append_int(line, capacity, length, static_cast<int>(callers[best].bytes >> 10));
        append(line, capacity, length, "k/");
        append_int(line, capacity, length, static_cast<int>(callers[best].count));
        append(line, capacity, length, (callers[best].caller & 0x80000000u) ? "@N:" : "@");
        append(line, capacity, length, digits);
        callers[best] = callers[--caller_count];
    }
}

HeapAllocationStats heap_first_fit_take_stats() {
    HeapAllocationStats taken = stats;
    stats = {};
    return taken;
}

int heap_first_fit_install() {
    int result = hook_install_pair(&alloc_hook, SEAM_SdkHeap_allocate, allocate, 0xE92D4FF8u, 0xE3510000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&free_hook, SEAM_SdkHeap_free, release, 0xE2411010u, 0xE2803024u);
}
