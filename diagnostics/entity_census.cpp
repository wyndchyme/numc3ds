#include "entity_census.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/seams.h"
#include "../core/util/string_util.h"
#include "../core/network/platform/network_clock.h"
#include "../core/runtime/game_heap.h"
#include "../core/opt/memory/heap_first_fit.h"
#include "../core/opt/memory/small_block_cache.h"

/* Level::tick calls this once per ticking entity (r1 = entity). w/ SD logging each call is timed + grouped by
   vtable, once a sec the busiest get reported as
   "NuMC3DS entity-census ticks=<lambda calls> us=<total> <vtable>:<calls>:<us> ..."
   calls / game ticks that second (~20) = how many are alive and ticking */

enum {
    TICKS_PER_MS = 268112,
    REPORT_INTERVAL_TICKS = 268111856u, /* one second */
    LINE_CAPACITY = 480,
    SLOTS = 64,
    REPORTED = 12,
};

struct TypeCost {
    u32 vtable, calls, ticks;
};

using TickLambdaFn = int (*)(void *, void *);

constinit static NuMC3DS_Hook tick_hook{};
constinit static TypeCost types[SLOTS]{};
constinit static u32 total_calls{}, total_ticks{}, other_calls{}, other_ticks{}, last_report{};

static u32 to_us(u32 ticks) {
    return static_cast<u32>(static_cast<unsigned long long>(ticks) * 1000u / TICKS_PER_MS);
}

static void hex(char *line, unsigned *length, u32 value) {
    char digits[9];
    for (int i = 7; i >= 0; i--) {
        digits[i] = "0123456789abcdef"[value & 15];
        value >>= 4;
    }
    digits[8] = 0;
    append(line, LINE_CAPACITY, length, digits);
}

/* game arenas embed the SDK heap at +24, free list starts at +60 (node: +4 size, +12 next)
   alloc searches it for best fit and free walks it, so fragment count is what every alloc pays */
enum { ARENA_FREE_HEAD = 60, ARENA_MUTEX = 0x58, NODE_SIZE = 4, NODE_NEXT = 12, NODE_LIMIT = 200000 };

static void heap_fields(char *line, unsigned *length, const char *name, void *arena) {
    if (!arena) {
        return;
    }
    void *mutex = static_cast<u8 *>(arena) + ARENA_MUTEX;
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_lock)(mutex);
    u32 nodes = 0, total = 0, largest = 0, small = 0;
    for (const u8 *node = *reinterpret_cast<const u8 *const *>(static_cast<u8 *>(arena) + ARENA_FREE_HEAD);
         node && nodes < NODE_LIMIT; node = *reinterpret_cast<const u8 *const *>(node + NODE_NEXT)) {
        u32 size = *reinterpret_cast<const u32 *>(node + NODE_SIZE);
        nodes++;
        total += size;
        largest = size > largest ? size : largest;
        small += size < 256;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_unlock)(mutex);
    append(line, LINE_CAPACITY, length, " ");
    append(line, LINE_CAPACITY, length, name);
    append(line, LINE_CAPACITY, length, "=");
    append_int(line, LINE_CAPACITY, length, static_cast<int>(nodes));
    append(line, LINE_CAPACITY, length, "/");
    append_int(line, LINE_CAPACITY, length, static_cast<int>(small));
    append(line, LINE_CAPACITY, length, "/");
    append_int(line, LINE_CAPACITY, length, static_cast<int>(total >> 10));
    append(line, LINE_CAPACITY, length, "k/");
    append_int(line, LINE_CAPACITY, length, static_cast<int>(largest >> 10));
    append(line, LINE_CAPACITY, length, "k");
}

static void heap_report() {
    const auto *heaps = reinterpret_cast<const GameHeapStateView *>(SEAM_GameHeap_state);
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS heap-census fragments/small/free/largest");
    heap_fields(line, &length, "system", heaps->system);
    heap_fields(line, &length, "linear", heaps->linear);
    heap_fields(line, &length, "graphics", heaps->graphics);
    heap_fields(line, &length, "small", heaps->small_graphics);
    HeapAllocationStats allocations = heap_first_fit_take_stats();
    append(line, sizeof(line), &length, " main-allocs=");
    append_int(line, sizeof(line), &length, static_cast<int>(allocations.calls));
    append(line, sizeof(line), &length, " main-alloc-us=");
    append_int(line, sizeof(line), &length, static_cast<int>(to_us(allocations.ticks)));
    SmallBlockCacheStats cache = small_block_cache_take_stats();
    append(line, sizeof(line), &length, " cache-hits=");
    append_int(line, sizeof(line), &length, static_cast<int>(cache.hits));
    append(line, sizeof(line), &length, " cache-bytes=");
    append_int(line, sizeof(line), &length, static_cast<int>(cache.cached_bytes));
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    length = 0;
    append(line, sizeof(line), &length, "NuMC3DS heap-users");
    heap_first_fit_describe(line, sizeof(line), &length);
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

static void report(u32 at) {
    last_report = at;
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS entity-census calls=");
    append_int(line, sizeof(line), &length, static_cast<int>(total_calls));
    append(line, sizeof(line), &length, " us=");
    append_int(line, sizeof(line), &length, static_cast<int>(to_us(total_ticks)));
    for (unsigned n = 0; n < REPORTED; n++) {
        TypeCost *best = nullptr;
        for (TypeCost &type : types) {
            if (type.calls && (!best || type.ticks > best->ticks)) {
                best = &type;
            }
        }
        if (!best) {
            break;
        }
        append(line, sizeof(line), &length, " ");
        hex(line, &length, best->vtable);
        append(line, sizeof(line), &length, ":");
        append_int(line, sizeof(line), &length, static_cast<int>(best->calls));
        append(line, sizeof(line), &length, ":");
        append_int(line, sizeof(line), &length, static_cast<int>(to_us(best->ticks)));
        best->calls = 0; /* reported */
    }
    append(line, sizeof(line), &length, " other=");
    append_int(line, sizeof(line), &length, static_cast<int>(other_calls));
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    for (TypeCost &type : types) {
        type = {};
    }
    total_calls = total_ticks = other_calls = other_ticks = 0;
    heap_report();
}

static int tick_entity(void *closure, void *entity) {
    if (!sd_logger_enabled() || !entity) {
        return reinterpret_cast<TickLambdaFn>(tick_hook.trampoline)(closure, entity);
    }
    u32 started = network_clock_ticks();
    int result = reinterpret_cast<TickLambdaFn>(tick_hook.trampoline)(closure, entity);
    u32 at = network_clock_ticks();
    u32 elapsed = at - started;
    u32 vtable = *static_cast<const u32 *>(entity);
    total_calls++;
    total_ticks += elapsed;
    unsigned slot = (vtable >> 2) % SLOTS;
    for (unsigned probe = 0; probe < SLOTS; probe++, slot = (slot + 1) % SLOTS) {
        if (types[slot].vtable == vtable || !types[slot].calls) {
            types[slot].vtable = vtable;
            types[slot].calls++;
            types[slot].ticks += elapsed;
            break;
        }
        if (probe == SLOTS - 1) {
            other_calls++;
            other_ticks += elapsed;
        }
    }
    if (at - last_report >= REPORT_INTERVAL_TICKS) {
        report(at);
    }
    return result;
}

int entity_census_install() {
    return hook_install_pair(&tick_hook, SEAM_Level_tickPlayers_tickWorld, tick_entity, 0xE92D4010u, 0xE5900000u);
}
