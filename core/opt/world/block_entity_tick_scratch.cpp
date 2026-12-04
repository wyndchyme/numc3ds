#include "block_entity_tick_scratch.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../runtime/thread_identity.h"

constinit static BlockEntityTickScratch *active_scratch{};
constinit static void *main_tls{};
constinit static NuMC3DS_Hook initialize_hook{}, release_hook{};

void block_entity_tick_scratch_begin(BlockEntityTickScratch *scratch) {
    scratch->data = nullptr;
    scratch->capacity = 0;
    scratch->previous = nullptr;
    void *thread = runtime_thread_identity();
    if (thread != main_tls) {
        if (reinterpret_cast<u32 (*)()>(SEAM_gstd_this_thread_get_id)() !=
            *reinterpret_cast<const u32 *>(SEAM_Game_mainThreadId)) {
            return;
        }
        main_tls = thread;
    }
    scratch->previous = active_scratch;
    active_scratch = scratch;
}

void block_entity_tick_scratch_end(BlockEntityTickScratch *scratch) {
    if (runtime_thread_identity() != main_tls) {
        return;
    }
    active_scratch = scratch->previous;
    reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(scratch->data);
}

/* each native invocation uses its own snapshot while callbacks run, nested ticks borrow another buffer, only
   inactive storage returns to the player tick */
[[gnu::used, gnu::noinline]] static void initialize_snapshot(unsigned char **vector) asm("initialize_snapshot");
[[gnu::used, gnu::noinline]] static void initialize_snapshot(unsigned char **vector) {
    BlockEntityTickScratch *scratch = runtime_thread_identity() == main_tls ? active_scratch : nullptr;
    unsigned char *data = scratch ? scratch->data : nullptr;
    vector[0] = vector[1] = data;
    vector[2] = data ? data + scratch->capacity : nullptr;
    if (scratch) {
        scratch->data = nullptr;
    }
}

[[gnu::used, gnu::noinline]] static void release_snapshot(unsigned char **vector) asm("release_snapshot");
[[gnu::used, gnu::noinline]] static void release_snapshot(unsigned char **vector) {
    BlockEntityTickScratch *scratch = runtime_thread_identity() == main_tls ? active_scratch : nullptr;
    unsigned char *data = vector[0];
    unsigned capacity = data ? static_cast<unsigned>(vector[2] - data) : 0;
    if (scratch && capacity > scratch->capacity) {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(scratch->data);
        scratch->data = data;
        scratch->capacity = capacity;
    } else if (scratch && !scratch->data) {
        scratch->data = data;
        scratch->capacity = capacity;
    } else {
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(data);
    }
}

/* entry at 0x00158E54: r5 = LevelChunk, SP+4 = its local snapshot vector
   saves r0-r3/r12/lr around init (24 byte aligned push). empty chunk unwinds the native 0x24 frame + saved
   r4-r11/lr, otherwise restore r0 = 0 and resume with the vector */
[[gnu::naked]] static void on_initialize_snapshot() {
    __asm__ volatile(
        "ldr r0, [r5, #0xb20]\n"
        "cmp r0, #0\n"
        "addeq sp, sp, #0x24\n"
        "popeq {r4-r11, pc}\n"
        "mov r0, #0\n"
        "push {r0-r3, r12, lr}\n"
        "add r0, sp, #28\n"
        "bl initialize_snapshot\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_tickBlockEntities_snapshotInitializeResume));
}

/* entry at 0x001592F0: SP+4 is the local snapshot vector, free or keep its storage, then skip the native vector
   teardown, preserves the native frame and callee-saved registers, Clobbers the call's volatile registers and flags */
[[gnu::naked]] static void on_release_snapshot() {
    __asm__ volatile(
        "add r0, sp, #4\n"
        "bl release_snapshot\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelChunk_tickBlockEntities_snapshotReleaseResume));
}

int block_entity_tick_scratch_install() {
    main_tls = runtime_thread_identity();
    int result = hook_install_pair(&initialize_hook, SEAM_LevelChunk_tickBlockEntities_snapshotInitializeHook,
                                   on_initialize_snapshot, 0xE58D0004u, 0xE58D0008u);
    if (result) {
        return result;
    }
    return hook_install_pair(&release_hook, SEAM_LevelChunk_tickBlockEntities_snapshotReleaseHook, on_release_snapshot,
                             0xE1CD00D4u, 0xE28D2004u);
}
