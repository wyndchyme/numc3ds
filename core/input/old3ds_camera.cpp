#include "old3ds_camera.h"
#include "old3ds_camera_hud.h"
#include "old3ds_camera_mapping.h"
#include "old3ds_circle_pad_pro.h"
#include "old3ds_touchpad.h"
#include "../hook_manager.h"
#include "../util/console_model.h"

enum {
    CONTROLLER_SLOTS = 4,
    INPUT_SAMPLE_OFFSET = 0x160,
    TOUCH_COORDINATES_OFFSET = 0x488,
    TOUCH_HELD_OFFSET = 0x48C,
    TOUCH_RELEASE_OFFSET = 0x494,
};

constinit static NuMC3DS_Hook camera_hook{}, update_hook{};
constinit static CameraInputState inputs[CONTROLLER_SLOTS]{};
constinit static CameraTouchpad touchpad{};
constinit static bool sampled_touch{}, consumed_touch{};

/* every slot samples the same touch screen, capture motion once per input update and hide a claimed drag from all
 * slots */
[[gnu::used, gnu::noinline]] static void update_camera(u8 *input, unsigned controller) asm("update_camera");
[[gnu::used, gnu::noinline]] static void update_camera(u8 *input, unsigned controller) {
    if (controller >= CONTROLLER_SLOTS) {
        return;
    }
    CameraSample *sample = reinterpret_cast<CameraSample *>(input + INPUT_SAMPLE_OFFSET);
    CameraMode mode = old3ds_camera_mode();
    int gameplay = camera_hud_gameplay_active();
    camera_mapping_apply(&inputs[controller], sample, mode, gameplay);

    if (!sampled_touch) {
        const s16 *touch = reinterpret_cast<const s16 *>(input + TOUCH_COORDINATES_OFFSET);
        consumed_touch = camera_touchpad_update(&touchpad, touch[0], touch[1], input[TOUCH_HELD_OFFSET] != 0,
                                                mode == CAMERA_MODE_TOUCHPAD && gameplay);
        sampled_touch = true;
    }
    if (consumed_touch) {
        input[TOUCH_HELD_OFFSET] = 0;
        input[TOUCH_RELEASE_OFFSET] = 0;
    }
}

static void update_input(void *input) {
    sampled_touch = false;
    consumed_touch = false;
    reinterpret_cast<void (*)(void *)>(update_hook.trampoline)(input);
    if (sampled_touch && old3ds_camera_mode() == CAMERA_MODE_TOUCHPAD && camera_hud_gameplay_active()) {
        camera_touchpad_turn(&touchpad);
    }
}

/* entry: r5 is the input manager and r8 is the controller slot, preserve core registers, CPSR flags, and d0-d7
   across the update with SP 8-byte aligned, then replay the displaced r0/r4 loads */
[[gnu::naked]] static void camera_input() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mrs r0, cpsr\n"
        "push {r0, r1}\n"
        "vpush {d0-d7}\n"
        "mov r0, r5\n"
        "mov r1, r8\n"
        "bl update_camera\n"
        "vpop {d0-d7}\n"
        "pop {r0, r1}\n"
        "msr cpsr_f, r0\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr r0, [r5, #0x14]\n"
        "ldr r4, [r0, #8]\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_InputPlatform_old3dsResume));
}

int old3ds_camera_install() {
    if (!console_is_old3ds()) {
        return 0;
    }
    int result = camera_hud_install();
    if (result) {
        return result;
    }
    result = circle_pad_pro_install();
    if (result) {
        return result;
    }
    result =
        hook_install_layer_pair(&update_hook, SEAM_InputPlatform_updateGamepad, update_input, 0xE92D4FF0u, 0xE24DD054u);
    if (result) {
        return result;
    }
    return hook_install_pair(&camera_hook, SEAM_InputPlatform_old3dsHook, camera_input, 0xE5950014u, 0xE5904008u);
}
