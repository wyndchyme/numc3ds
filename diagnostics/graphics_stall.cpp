#include "graphics_stall.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/runtime/system_tick.h"
#include "../core/util/string_util.h"
#include <3ds.h>

namespace {
constexpr u64 timeout_ticks = 30ULL * SYSCLOCK_ARM11;
constexpr unsigned line_capacity = 512;
constexpr u32 top_vblank_offset = 0x154;
constexpr u32 bottom_vblank_offset = 0x158;
constexpr u32 top_callback_offset = 0x15c;
constexpr u32 gpu_relay_offset = 0x1c;
constexpr u32 relay_shared_queue_offset = 0x34;
constexpr u32 pdc_suppressed_mask = 1u << 24;
constinit NuMC3DS_Hook wait_hook{};

const volatile u8 *command_queue_state() {
    return reinterpret_cast<const volatile u8 *>(SEAM_nngxCommandQueue_state);
}

u32 read_word(const volatile u8 *object, u32 offset) {
    return *reinterpret_cast<const volatile u32 *>(object + offset);
}

void field(char *line, unsigned &length, const char *name, u32 value) {
    append(line, line_capacity, &length, name);
    append_u32_checked(line, line_capacity, value);
    length = text_len(line);
}

[[noreturn]] void stalled(const char *phase, const GraphicsDisplayWait *display_wait = nullptr) {
    if (sd_logger_enabled()) {
        char line[line_capacity];
        unsigned length = 0;
        append(line, sizeof(line), &length, "NuMC3DS graphics-stall phase=");
        append(line, sizeof(line), &length, phase);
        const auto *gpu = command_queue_state();
        field(line, length, " busy=", gpu[0x11]);
        field(line, length, " fence=", gpu[0x18]);
        field(line, length, " vblank-top=", read_word(gpu, top_vblank_offset));
        field(line, length, " vblank-bottom=", read_word(gpu, bottom_vblank_offset));
        if (display_wait) {
            field(line, length, " vblank-top-start=", display_wait->top_vblank);
            field(line, length, " vblank-bottom-start=", display_wait->bottom_vblank);
            field(line, length, " vblank-top-callback=", read_word(gpu, top_callback_offset));
            const auto *gsp = reinterpret_cast<const volatile u8 *>(SEAM_GspGpu_state);
            const auto *relay = reinterpret_cast<const volatile u8 *>(read_word(gsp, gpu_relay_offset));
            if (relay) {
                const auto *shared_queue =
                    reinterpret_cast<const volatile u8 *>(read_word(relay, relay_shared_queue_offset));
                if (shared_queue) {
                    field(line, length, " pdc-suppressed=", (read_word(shared_queue, 0) & pdc_suppressed_mask) != 0);
                }
            }
        }
        const auto *queue = *reinterpret_cast<const u32 *const volatile *>(gpu + 0xA0);
        if (queue) {
            field(line, length, " command-count=", queue[0x20 / 4]);
            field(line, length, " submitted=", queue[0x24 / 4]);
            field(line, length, " completed=", queue[0x28 / 4]);
        }
        const auto *device = *reinterpret_cast<const u8 *const volatile *>(SEAM_DisplayContext_instance);
        if (device) {
            field(line, length, " display0=", device[0x184]);
            field(line, length, " display1=", device[0x185]);
            field(line, length, " display2=", device[0x186]);
            field(line, length, " target0=", device[0x187]);
            field(line, length, " target1=", device[0x188]);
        }
        append(line, sizeof(line), &length, "\n");
        s->host.debug_string(line, length);
        sd_logger_flush();
    }
    // keep GPU resources intact for the crash report
    svcBreak(USERBREAK_PANIC);
    svcExitProcess();
}

void gpu_timeout() {
    stalled("gpu-completion");
}

void wait_for_gpu() {
    // the SDK initializes this state after module installation, Configure it when it is first used
    using SetTimeout = void (*)(s64, void (*)());
    const bool enabled = sd_logger_enabled() != 0;
    reinterpret_cast<SetTimeout>(SEAM_nngxSetTimeout)(enabled ? static_cast<s64>(timeout_ticks) : 0,
                                                      enabled ? gpu_timeout : nullptr);
    reinterpret_cast<void (*)()>(wait_hook.trampoline)();
}
}  // namespace

u64 graphics_stall_deadline() {
    return sd_logger_enabled() ? system_tick() + timeout_ticks : 0;
}

GraphicsDisplayWait graphics_stall_begin_display_wait() {
    const u64 deadline = graphics_stall_deadline();
    if (!deadline) {
        return {};
    }
    const auto *gpu = command_queue_state();
    return {deadline, read_word(gpu, top_vblank_offset), read_word(gpu, bottom_vblank_offset)};
}

void graphics_stall_check_display(const GraphicsDisplayWait &wait) {
    if (wait.deadline && system_tick() >= wait.deadline) {
        stalled("display-slots", &wait);
    }
}

void graphics_stall_check_submission(u64 deadline) {
    if (deadline && system_tick() >= deadline) {
        stalled("gx-command-ring");
    }
}

int graphics_stall_install() {
    return hook_install_layer_pair(&wait_hook, SEAM_nngxWaitCmdlistDone, wait_for_gpu, 0xE92D4070u, 0xE3A05000u);
}
