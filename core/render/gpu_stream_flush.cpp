#include <atomic>
#include "gpu_stream_flush.h"
#include "../hook_manager.h"
#include "../runtime/thread_identity.h"
#include "../seams.h"
#include "../state.h"
#include "../../diagnostics/graphics_stall.h"
#include <3ds.h>

enum { MAX_REGIONS = 32, BUFFER_CAPACITY = 0x0C, BUFFER_CURSOR = 0x10 };
// GspGpu::SubmitGxCommand returns this result when all 15 shared command slots are occupied
constexpr u32 gx_command_ring_full = 0xD8A02A02u;

struct Region {
    u32 address, size;
};

using AppendBuffer = void (*)(void *, void *, int, const void *, int);
using FlushBuffer = u32 (*)(u32, u32);
using SubmitCommand = u32 (*)(void *, const void *);

constinit static NuMC3DS_Hook append_hook{}, flush_hook{}, submit_hook{}, free_hook{}, advance_hook{};
constinit static Region regions[MAX_REGIONS]{};
constinit static unsigned region_count{};
constinit static std::atomic<void *> scope_owner{};

/* the SDK uses this recursive mutex for command-list submission and callbacks */
static void lock() {
    reinterpret_cast<void (*)()>(SEAM_LockGspGpuState)();
}

static void unlock() {
    reinterpret_cast<void (*)()>(SEAM_UnlockGspGpuState)();
}

static void flush_pending() {
    if (!region_count) {
        return;
    }
    FlushBuffer flush = reinterpret_cast<FlushBuffer>(flush_hook.trampoline);
    u32 first = regions[0].address;
    Region last = regions[region_count - 1];
    u32 result = flush(first, last.address + last.size - first);
    if (static_cast<int>(result) < 0 && region_count > 1) {
        for (unsigned i = 0; i < region_count; i++) {
            flush(regions[i].address, regions[i].size);
        }
    }
    region_count = 0;
}

static u32 flush_buffer(u32 address, u32 size) {
    if (std::atomic_load_explicit(&scope_owner, std::memory_order_acquire) != runtime_thread_identity() || !size ||
        address > ~0u - size) {
        return (reinterpret_cast<FlushBuffer>(flush_hook.trampoline))(address, size);
    }
    if (region_count && (region_count == MAX_REGIONS ||
                         regions[region_count - 1].address + regions[region_count - 1].size != address)) {
        flush_pending();
    }
    regions[region_count++] = (Region){address, size};
    return 0;
}

static void append_buffer(void *buffer, void *context, int stride, const void *source, int count) {
    const u8 *bytes = static_cast<const u8 *>(buffer);
    unsigned long long length =
        static_cast<unsigned long long>(static_cast<unsigned>(stride)) * static_cast<unsigned>(count);
    lock();
    u32 capacity = *reinterpret_cast<const u32 *>(bytes + BUFFER_CAPACITY),
        cursor = *reinterpret_cast<const u32 *>(bytes + BUFFER_CURSOR);
    if (stride <= 0 || count <= 0 || cursor > capacity || length > capacity - cursor) {
        flush_pending();
        unlock();
        reinterpret_cast<AppendBuffer>(append_hook.trampoline)(buffer, context, stride, source, count);
        return;
    }
    void *previous = std::atomic_load_explicit(&scope_owner, std::memory_order_relaxed);
    std::atomic_store_explicit(&scope_owner, runtime_thread_identity(), std::memory_order_release);
    reinterpret_cast<AppendBuffer>(append_hook.trampoline)(buffer, context, stride, source, count);
    std::atomic_store_explicit(&scope_owner, previous, std::memory_order_release);
    unlock();
}

static u32 submit_command(void *queue, const void *command) {
    lock();
    flush_pending();
    u32 result = reinterpret_cast<SubmitCommand>(submit_hook.trampoline)(queue, command);
    if (result == gx_command_ring_full) {
        const u64 deadline = graphics_stall_deadline();
        do {
            graphics_stall_check_submission(deadline);
            // GSP consumes this ring independently of the application's GX callback thread
            svcSleepThread(100000);
            result = reinterpret_cast<SubmitCommand>(submit_hook.trampoline)(queue, command);
        } while (result == gx_command_ring_full);
    }
    unlock();
    return result;
}

static void process_free_queue() {
    lock();
    flush_pending();
    unlock();
    reinterpret_cast<void (*)()>(free_hook.trampoline)();
}

static void advance_frame(void *context) {
    lock();
    flush_pending();
    unlock();
    reinterpret_cast<void (*)(void *)>(advance_hook.trampoline)(context);
}

int gpu_stream_flush_install() {
    int result =
        hook_install_layer_pair(&flush_hook, SEAM_SubmitGpuBufferCacheCommand, flush_buffer, 0xE1A00000u, 0xE92D4070u);
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&submit_hook, SEAM_GspGpuSubmitGxCommand, submit_command, 0xE92D47F0u, 0xE5903000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&free_hook, SEAM_ProcessDeferredGpuResourceFreeQueue, process_free_queue,
                                     0xE92D4070u, 0xE59F508Cu);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&advance_hook, SEAM_AdvanceGpuBufferFrameAndResetCursors, advance_frame,
                                     0xE92D4070u, 0xE1A06000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&append_hook, SEAM_AppendGpuBufferDataAtCursor, append_buffer, 0xE92D47F0u,
                                   0xE24DD008u);
}
