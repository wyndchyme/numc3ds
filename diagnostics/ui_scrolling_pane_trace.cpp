#include "sd_logger.h"
#include "ui_scrolling_pane_trace.h"
#include "../core/hook_manager.h"
#include "../core/state.h"

constinit static NuMC3DS_Hook callback_hook{};

/* log only an invalid completion dispatch, before the native call, the pane and table addresses identify which
   object it belongs to and the destructor/dispatch lineage */
[[gnu::used, gnu::noinline]] static void capture_callback(const unsigned *pane) asm("capture_callback");
[[gnu::used, gnu::noinline]] static void capture_callback(const unsigned *pane) {
    if (!sd_logger_enabled()) {
        return;
    }
    const unsigned *table = reinterpret_cast<const unsigned *>(pane[0]);
    if (table[0x8C / 4]) {
        return;
    }
    char line[256];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS scroll-fault pane vt iface dtor delete render end flags game:\n");
    unsigned values[] = {reinterpret_cast<unsigned>(pane),
                         pane[0],
                         pane[1],
                         table[0],
                         table[1],
                         table[0x1C / 4],
                         table[0x8C / 4],
                         pane[0x40 / 4],
                         pane[0x38 / 4]};
    for (unsigned i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        append_int(line, sizeof(line), &length, static_cast<int>(values[i]));
        append(line, sizeof(line), &length, i == 8 ? "\n" : " ");
    }
    s->host.debug_string(line, length);
}

[[gnu::naked]] static void on_callback() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r4\n"
        "bl capture_callback\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr r0, [r4]\n"
        "ldr r1, [r0, #0x8c]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_ScrollingPane_decelerationCallbackResume));
}

int ui_scrolling_pane_trace_install() {
    return hook_install_pair(&callback_hook, SEAM_ScrollingPane_decelerationCallbackHook, on_callback, 0xE5940000u,
                             0xE590108Cu);
}
