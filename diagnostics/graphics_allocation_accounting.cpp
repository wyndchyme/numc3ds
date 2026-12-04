#include <atomic>
#include <3ds.h>
#include "graphics_allocation_accounting.h"
#include "network_debug.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/seams.h"

enum {
    ENTRY_CAPACITY = 8192, /* Power of two. 96 KiB, allocated when logging starts */
    SITE_CAPACITY = 512,
    REPORT_INTERVAL_MS = 10000,

    LOCATION_FCRAM = 0x10000,
    LOCATION_VRAM_A = 0x20000,
    LOCATION_VRAM_B = 0x30000,
    VRAM_A_TOP = 0x60,
    VRAM_B_TOP = 0x64,
    ARENA_TOTAL_SLOT = 0x10 / 4,
    ARENA_CONTAINS_SLOT = 0x18 / 4,
    ARENA_MUTEX = 0x58,
    ARENA_FREE_HEAD = 0x3C,
    FREE_NODE_SIZE = 1,
    FREE_NODE_NEXT = 3,
    CONTENTION_SLEEP_NS = 100000,
};

enum { ARENA_MAIN, ARENA_GRAPHICS, ARENA_SMALL_GRAPHICS, ARENA_STREAMING, ARENA_OTHER, ARENA_COUNT };

/* w/ SD logging, render device resources get attributed to whoever allocated. FCRAM records expire at
   FreeFromOwningGameHeap, arena membership via native contains. VRAM is a bump allocator so sum per caller and
   report top pointers. anything outside these calls or made before logging shows as untracked */

static const unsigned arena_offsets[ARENA_OTHER] = {0x10, 0x14, 0x18, 0x1C};
static const char *const arena_names[ARENA_COUNT] = {"main", "graphics", "small-graphics", "streaming", "other"};

enum { KIND_HEAP, KIND_RESOURCE, KIND_VRAM_A, KIND_VRAM_B, KIND_COUNT };
static const char *const kind_names[KIND_COUNT] = {"heap", "resource", "vram-a", "vram-b"};

struct GraphicsAllocationEntry {
    u32 pointer;
    u32 size;
    u16 site;
    u8 arena;
    u8 used;
};

struct Site {
    u32 caller;
    u32 detail; /* heap selector, or resource usage */
    u8 kind;
    u8 reserved[3];
    u32 live_bytes;
    u32 live_count;
    u32 peak_bytes;
    u32 allocations;
    u32 total_bytes;
    u32 arena_bytes[ARENA_COUNT];
};

using ResourceAllocFn = void *(*)(void *, u32, u32, u32, u32);
using GraphicsResourceAllocFn = void *(*)(u32, u32, u32, u32);

constinit static NuMC3DS_Hook resource_hook{}, graphics_resource_hook{}, free_hook{};
constinit static GraphicsAllocationEntry *entries{};
constinit static Site sites[SITE_CAPACITY]{};
constinit static unsigned site_count{}, entry_count{}, dropped_entries{}, dropped_sites{};
constinit static u32 arena_live[ARENA_COUNT]{};
constinit static unsigned generation{};
constinit static u32 last_report_ms{};
constinit static void *last_device{};
constinit static std::atomic_flag lock{};
constinit static std::atomic_flag creating_table{};

static void lock_acquire() {
    while (std::atomic_flag_test_and_set_explicit(&lock, std::memory_order_acquire)) {
        svcSleepThread(CONTENTION_SLEEP_NS);
    }
}

static void lock_release() {
    std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
}

static u32 now_ms() {
    return (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
}

static void *arena_at(unsigned index) {
    return *reinterpret_cast<void *const *>(reinterpret_cast<const u8 *>(SEAM_GameHeap_state) + arena_offsets[index]);
}

/* the graphics, small-graphics and streaming arenas are carved from the main
   arena's linear block, whose contains method also covers them */
static const unsigned arena_search_order[ARENA_OTHER] = {ARENA_GRAPHICS, ARENA_SMALL_GRAPHICS, ARENA_STREAMING,
                                                         ARENA_MAIN};

static unsigned arena_of(const void *pointer) {
    for (unsigned order = 0; order < ARENA_OTHER; order++) {
        unsigned i = arena_search_order[order];
        void *arena = arena_at(i);
        if (arena && reinterpret_cast<int (*)(void *, const void *)>(
                         (*static_cast<void ***>(arena))[ARENA_CONTAINS_SLOT])(arena, pointer)) {
            return i;
        }
    }
    return ARENA_OTHER;
}

/* clears all records when logging restarts, so live counts start from a known point */
static int prepare() {
    if (!sd_logger_enabled()) {
        return 0;
    }
    if (!entries) {
        /* the table's own allocation re-enters the heap hook */
        if (std::atomic_flag_test_and_set_explicit(&creating_table, std::memory_order_acquire)) {
            return 0;
        }
        GraphicsAllocationEntry *table = static_cast<GraphicsAllocationEntry *>(s->host.heap_alloc(ENTRY_CAPACITY * sizeof(GraphicsAllocationEntry)));
        if (table) {
            zero(table, ENTRY_CAPACITY * sizeof(GraphicsAllocationEntry));
        }
        entries = table;
        std::atomic_flag_clear_explicit(&creating_table, std::memory_order_release);
        if (!entries) {
            return 0;
        }
        generation = sd_logger_generation() + 1u;
    }
    if (generation != sd_logger_generation()) {
        zero(entries, ENTRY_CAPACITY * sizeof(GraphicsAllocationEntry));
        zero(sites, sizeof(sites));
        zero(arena_live, sizeof(arena_live));
        site_count = entry_count = dropped_entries = dropped_sites = 0;
        generation = sd_logger_generation();
        last_report_ms = now_ms();
    }
    return 1;
}

static unsigned entry_slot(u32 pointer) {
    return ((pointer >> 3) * 2654435761u) & (ENTRY_CAPACITY - 1u);
}

static Site *site_for(u32 caller, u32 detail, u8 kind) {
    for (unsigned i = 0; i < site_count; i++) {
        if (sites[i].caller == caller && sites[i].detail == detail && sites[i].kind == kind) {
            return &sites[i];
        }
    }
    if (site_count >= SITE_CAPACITY) {
        dropped_sites++;
        return nullptr;
    }
    Site *site = &sites[site_count++];
    site->caller = caller;
    site->detail = detail;
    site->kind = kind;
    return site;
}

static void site_add(Site *site, unsigned arena, u32 size) {
    site->allocations++;
    site->total_bytes += size;
    site->live_bytes += size;
    site->live_count++;
    site->arena_bytes[arena] += size;
    if (site->live_bytes > site->peak_bytes) {
        site->peak_bytes = site->live_bytes;
    }
}

static void entry_remove_locked(u32 pointer) {
    unsigned slot = entry_slot(pointer);
    for (unsigned probe = 0; probe < ENTRY_CAPACITY; probe++, slot = (slot + 1u) & (ENTRY_CAPACITY - 1u)) {
        GraphicsAllocationEntry *entry = &entries[slot];
        if (!entry->used) {
            return;
        }
        if (entry->used && entry->pointer == pointer) {
            Site *site = &sites[entry->site];
            site->live_bytes -= entry->size;
            site->live_count--;
            site->arena_bytes[entry->arena] -= entry->size;
            arena_live[entry->arena] -= entry->size;
            unsigned hole = slot;
            unsigned next = (hole + 1u) & (ENTRY_CAPACITY - 1u);
            while (entries[next].used) {
                unsigned home = entry_slot(entries[next].pointer);
                unsigned distance = (next - home) & (ENTRY_CAPACITY - 1u);
                unsigned to_hole = (next - hole) & (ENTRY_CAPACITY - 1u);
                if (distance >= to_hole) {
                    entries[hole] = entries[next];
                    hole = next;
                }
                next = (next + 1u) & (ENTRY_CAPACITY - 1u);
                if (next == slot) {
                    break;
                }
            }
            zero(&entries[hole], sizeof(GraphicsAllocationEntry));
            entry_count--;
            return;
        }
    }
}

static void record(u32 pointer, u32 size, u32 caller, u32 detail, u8 kind) {
    unsigned arena = arena_of(reinterpret_cast<const void *>(pointer));
    lock_acquire();
    entry_remove_locked(pointer); /* a resource re-attributes its own heap block */
    Site *site = site_for(caller, detail, kind);
    unsigned slot = entry_slot(pointer);
    GraphicsAllocationEntry *target = nullptr;
    for (unsigned probe = 0; site && probe < ENTRY_CAPACITY; probe++, slot = (slot + 1u) & (ENTRY_CAPACITY - 1u)) {
        if (!entries[slot].used) {
            target = &entries[slot];
            break;
        }
    }
    if (!target) {
        dropped_entries++;
    } else {
        *target = (GraphicsAllocationEntry){pointer, size, static_cast<u16>(site - sites), static_cast<u8>(arena), 1};
        entry_count++;
        site_add(site, arena, size);
        arena_live[arena] += size;
    }
    lock_release();
}

static void record_vram(u32 size, u32 caller, u32 usage, u8 kind) {
    lock_acquire();
    Site *site = site_for(caller, usage, kind);
    if (site) {
        site->allocations++;
        site->total_bytes += size;
    }
    lock_release();
}

static void on_heap_free(void *pointer, int selector) {
    if (pointer && entries && sd_logger_enabled() && generation == sd_logger_generation()) {
        lock_acquire();
        entry_remove_locked(reinterpret_cast<u32>(pointer));
        lock_release();
    }
    reinterpret_cast<void (*)(void *, int)>(free_hook.trampoline)(pointer, selector);
}

static void maybe_report() {
    u32 now = now_ms();
    if (now - last_report_ms >= REPORT_INTERVAL_MS) {
        last_report_ms = now;
        graphics_allocation_accounting_report("periodic");
    }
}

static void record_resource(void *pointer, u32 location, u32 usage, u32 size, u32 caller) {
    if (location == LOCATION_FCRAM) {
        record(reinterpret_cast<u32>(pointer), size, caller, usage, KIND_RESOURCE);
    } else if (location == LOCATION_VRAM_A || location == LOCATION_VRAM_B) {
        record_vram(size, caller, usage, location == LOCATION_VRAM_A ? KIND_VRAM_A : KIND_VRAM_B);
    }
    maybe_report();
}

/* callers of AllocateGraphicsResourceMemory are recorded by its own hook */
static void *on_resource_alloc(void *device, u32 location, u32 usage, u32 argument, u32 size) {
    void *pointer =
        reinterpret_cast<ResourceAllocFn>(resource_hook.trampoline)(device, location, usage, argument, size);
    u32 caller = reinterpret_cast<u32>(__builtin_return_address(0));
    if (pointer && prepare()) {
        last_device = device;
        if (caller != SEAM_RenderDevice_allocateGraphicsResourceReturn) {
            record_resource(pointer, location, usage, size, caller);
        }
    }
    return pointer;
}

static void *on_graphics_resource_alloc(u32 location, u32 usage, u32 argument, u32 size) {
    void *pointer =
        reinterpret_cast<GraphicsResourceAllocFn>(graphics_resource_hook.trampoline)(location, usage, argument, size);
    if (pointer && prepare()) {
        record_resource(pointer, location, usage, size, reinterpret_cast<u32>(__builtin_return_address(0)));
    }
    return pointer;
}

static u32 arena_free_bytes(void *arena) {
    void *mutex = static_cast<u8 *>(arena) + ARENA_MUTEX;
    u32 bytes = 0;
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_lock)(mutex);
    for (const u32 *node = *reinterpret_cast<const u32 *const *>(static_cast<const u8 *>(arena) + ARENA_FREE_HEAD);
         node; node = reinterpret_cast<const u32 *>(node[FREE_NODE_NEXT])) {
        bytes += node[FREE_NODE_SIZE];
    }
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_unlock)(mutex);
    return bytes;
}

static void report_arenas(const char *reason) {
    for (unsigned i = 0; i < ARENA_COUNT; i++) {
        u32 total = 0;
        u32 free_bytes = 0;
        void *arena = i < ARENA_OTHER ? arena_at(i) : nullptr;
        if (arena) {
            total = reinterpret_cast<u32 (*)(void *)>((*static_cast<void ***>(arena))[ARENA_TOTAL_SLOT])(arena);
            free_bytes = arena_free_bytes(arena);
        }
        if (net_log_open(NET_LOG_INFO, "graphics_alloc", "arena")) {
            net_log_text("reason", reason);
            net_log_text("arena", arena_names[i]);
            net_log_dec("total", total);
            net_log_dec("used", total - free_bytes);
            net_log_dec("free", free_bytes);
            net_log_dec("tracked-live", arena_live[i]);
            net_log_signed("untracked", static_cast<s32>(total - free_bytes - arena_live[i]));
            net_log_close();
        }
    }
    if (last_device && net_log_open(NET_LOG_INFO, "graphics_alloc", "vram")) {
        net_log_text("reason", reason);
        net_log_hex("vram-a-top", *reinterpret_cast<const u32 *>(static_cast<const u8 *>(last_device) + VRAM_A_TOP));
        net_log_hex("vram-b-top", *reinterpret_cast<const u32 *>(static_cast<const u8 *>(last_device) + VRAM_B_TOP));
        net_log_close();
    }
}

/* every site with live bytes or VRAM requests, largest live bytes first */
static void report_sites(const char *reason) {
    static Site snapshot[SITE_CAPACITY];
    lock_acquire();
    unsigned count = site_count;
    cp(snapshot, sites, count * sizeof(Site));
    unsigned live_entries = entry_count;
    unsigned lost_entries = dropped_entries;
    unsigned lost_sites = dropped_sites;
    lock_release();
    for (unsigned i = 1; i < count; i++) {
        Site current = snapshot[i];
        unsigned j = i;
        for (; j > 0 && snapshot[j - 1].live_bytes < current.live_bytes; j--) {
            snapshot[j] = snapshot[j - 1];
        }
        snapshot[j] = current;
    }
    if (net_log_open(NET_LOG_INFO, "graphics_alloc", "summary")) {
        net_log_text("reason", reason);
        net_log_dec("sites", count);
        net_log_dec("live-entries", live_entries);
        net_log_dec("dropped-entries", lost_entries);
        net_log_dec("dropped-sites", lost_sites);
        net_log_close();
    }
    for (unsigned i = 0; i < count; i++) {
        const Site *site = &snapshot[i];
        int vram = site->kind == KIND_VRAM_A || site->kind == KIND_VRAM_B;
        if (!site->live_bytes && !vram) {
            continue;
        }
        if (net_log_open(NET_LOG_INFO, "graphics_alloc", "site")) {
            net_log_text("reason", reason);
            net_log_hex("caller", site->caller);
            net_log_text("kind", kind_names[site->kind]);
            net_log_hex("detail", site->detail);
            net_log_dec("live", site->live_bytes);
            net_log_dec("count", site->live_count);
            net_log_dec("peak", site->peak_bytes);
            net_log_dec("allocs", site->allocations);
            net_log_dec("total", site->total_bytes);
            net_log_dec("graphics", site->arena_bytes[ARENA_GRAPHICS]);
            net_log_dec("small", site->arena_bytes[ARENA_SMALL_GRAPHICS]);
            net_log_dec("main", site->arena_bytes[ARENA_MAIN]);
            net_log_dec("stream", site->arena_bytes[ARENA_STREAMING]);
            net_log_dec("other", site->arena_bytes[ARENA_OTHER]);
            net_log_close();
        }
    }
}

void graphics_allocation_accounting_report(const char *reason) {
    if (!entries || !sd_logger_enabled() || generation != sd_logger_generation()) {
        return;
    }
    report_arenas(reason);
    report_sites(reason);
}

int graphics_allocation_accounting_install() {
    /* Account at the native heap-selection and render-resource boundaries to keep per-allocation tracking
       bounded */
    int result = hook_install_layer_pair(&free_hook, SEAM_Heap_free, on_heap_free, 0xE3500000u, 0x012FFF1Eu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&resource_hook, SEAM_RenderDevice_allocateResourceMemory, on_resource_alloc,
                                     0xE92D41F0u, 0xE1A08001u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&graphics_resource_hook, SEAM_RenderDevice_allocateGraphicsResource,
                                   on_graphics_resource_alloc, 0xE92D40F8u, 0xE1A04003u);
}
