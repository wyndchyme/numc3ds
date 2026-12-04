#include <atomic>
#include <3ds.h>
#include "old3ds_circle_pad_pro.h"
#include "../hook_manager.h"
#include "../runtime/sdk_thread.h"
#include "../settings/old3ds_camera_settings.h"
#include "../state.h"

enum {
    WORKER_STACK_BYTES = 8192,
    WORKER_PRIORITY = 0x38,
    /* let the kernel place the thread on the application's default core */
    WORKER_DEFAULT_CORE = -2,
    ACCESSORY_PERIOD = 8,
    ACCESSORY_STATUS_FAILED = 2,
    TICK_NANOSECONDS = 100000000,
    /* connection attempts repeat every 2.5 seconds */
    RETRY_TICKS = 25,
};

constinit static NuMC3DS_Hook connect_hook{}, shutdown_hook{};
constinit static SdkThread worker_thread{};
constinit static std::atomic<u32> stop_requested{};
constinit static u32 worker_started{};

static int accessory_initialized() {
    return *reinterpret_cast<volatile const u8 *>(SEAM_Accessory_initializedFlag) != 0;
}

static int accessory_status() {
    return (reinterpret_cast<int (*)()>(SEAM_Accessory_getStatus))();
}

static int accessory_streaming() {
    return (reinterpret_cast<int (*)()>(SEAM_Accessory_isStreaming))();
}

static int accessory_start() {
    return (reinterpret_cast<int (*)(int, int)>(SEAM_Accessory_startStreaming))(0, ACCESSORY_PERIOD);
}

static void accessory_stop() {
    reinterpret_cast<int (*)()>(SEAM_Accessory_stopStreaming)();
}

static void sleep_tick() {
    svcSleepThread(TICK_NANOSECONDS);
}

/* streaming follows the selected mode, so switching modes in game connects or releases the accessory */
static void accessory_worker(void *) {
    while (!std::atomic_load_explicit(&stop_requested, std::memory_order_acquire)) {
        if (accessory_initialized()) {
            if (old3ds_camera_mode() == CAMERA_MODE_CIRCLE_PAD_PRO) {
                if (accessory_status() == ACCESSORY_STATUS_FAILED) {
                    accessory_stop();
                }
                if (!accessory_streaming()) {
                    accessory_start();
                    for (int tick = 0;
                         tick < RETRY_TICKS && !std::atomic_load_explicit(&stop_requested, std::memory_order_acquire);
                         ++tick) {
                        sleep_tick();
                    }
                }
            } else if (accessory_streaming()) {
                accessory_stop();
            }
        }
        sleep_tick();
    }
}

[[gnu::used, gnu::noinline]] static void start_worker() asm("start_worker");
[[gnu::used, gnu::noinline]] static void start_worker() {
    if (worker_started || old3ds_camera_mode() != CAMERA_MODE_CIRCLE_PAD_PRO) {
        return;
    }
    worker_started = 1;
    sdk_thread_start(&worker_thread, &s->host, accessory_worker, nullptr, WORKER_STACK_BYTES, WORKER_PRIORITY,
                     WORKER_DEFAULT_CORE);
}

/* the worker must finish before the accessory library releases its state */
[[gnu::used, gnu::noinline]] static void stop_worker() asm("stop_worker");
[[gnu::used, gnu::noinline]] static void stop_worker() {
    std::atomic_store_explicit(&stop_requested, 1, std::memory_order_release);
    sdk_thread_join(&worker_thread, -1);
}

/* entry replaces the connection check that Old 3DS startup bypasses, registers and d0-d7 are preserved around the
   call, SP stays 8-byte aligned, then the stock code continues at the link-up path */
[[gnu::naked]] static void connect_entry() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "vpush {d0-d7}\n"
        "bl start_worker\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_InputPlatform_extraPadResume));
}

/* entry is the accessory shutdown function, join the worker, replay the displaced prologue, and continue */
[[gnu::naked]] static void shutdown_entry() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "bl stop_worker\n"
        "pop {r0-r3, r12, lr}\n"
        "push {r4, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_InputPlatform_accessoryShutdownResume));
}

int circle_pad_pro_install() {
    int result =
        hook_install_pair(&connect_hook, SEAM_InputPlatform_extraPadHook, connect_entry, 0xEA00000Cu, 0xE3500002u);
    if (result) {
        return result;
    }
    return hook_install_pair(&shutdown_hook, SEAM_InputPlatform_accessoryShutdownHook, shutdown_entry, 0xE92D4010u,
                             0xE59F4048u);
}
