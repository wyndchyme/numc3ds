#include "worker_completion.h"
#include "auxiliary_workers.h"
#include "../hook_manager.h"
#include "../seams.h"

enum {
    WORKER_POOL_WORKERS_BEGIN = 0xE8,
    WORKER_POOL_WORKERS_END = 0xEC,
    WORKER_POOL_COMPLETION_CURSOR = 0x58,
};

constinit static NuMC3DS_Hook budget_exit_hook{};
constinit static unsigned next_streaming_worker{};
/* poll the streaming group through native dequeue, which does the completion locking, publication, and cleanup */
[[gnu::used, gnu::noinline]] static void complete_streaming_job(void *pool) {
    const unsigned char *bytes = static_cast<const unsigned char *>(pool);
    void *const *workers = *reinterpret_cast<void *const *const *>(bytes + 4);
    void *const *end = *reinterpret_cast<void *const *const *>(bytes + 8);
    unsigned index = next_streaming_worker;

    if (workers != end) {
        unsigned int count = static_cast<unsigned>(end - workers);
        if (index >= count) {
            index = 0;
        }
        for (unsigned attempted = 0; attempted < count; attempted++) {
            void *worker = workers[index];
            if (++index == count) {
                index = 0;
            }
            next_streaming_worker = index;
            if (worker && *static_cast<const unsigned char *>(worker) &&
                reinterpret_cast<int (*)(void *)>(SEAM_BackgroundWorker_popAndDispatchJob)(worker)) {
                return;
            }
        }
    }
    /* Auxiliary workers belong to no group, their jobs complete here too */
    for (unsigned i = 0; i < auxiliary_worker_count(); i++) {
        if (reinterpret_cast<int (*)(void *)>(SEAM_BackgroundWorker_popAndDispatchJob)(auxiliary_worker_at(i))) {
            return;
        }
    }
}

/* the native loop advances its cursor only while budget remains, Rotate at the
 * exhausted exit as well so a long-running worker cannot monopolize each frame */
[[gnu::used, gnu::noinline]] static void finish_exhausted_budget(void *pool,
                                                                 int no_starting_budget) asm("finish_exhausted_budget");
[[gnu::used, gnu::noinline]] static void finish_exhausted_budget(void *pool, int no_starting_budget) {
    unsigned char *bytes = static_cast<unsigned char *>(pool);
    void *const *workers = *reinterpret_cast<void *const *const *>(bytes + WORKER_POOL_WORKERS_BEGIN);
    void *const *end = *reinterpret_cast<void *const *const *>(bytes + WORKER_POOL_WORKERS_END);
    unsigned *cursor = reinterpret_cast<unsigned *>(bytes + WORKER_POOL_COMPLETION_CURSOR);
    unsigned count = workers == end ? 0 : static_cast<unsigned>(end - workers);

    if (count) {
        if (*cursor >= count) {
            *cursor = 0;
        }
        /* a frame with no spare budget must still advance cooperative work,
         * including the sound catalogue reloaded between worlds */
        if (no_starting_budget && workers[*cursor]) {
            reinterpret_cast<int (*)(void *)>(SEAM_BackgroundWorker_processOneJob)(workers[*cursor]);
        }
        *cursor = *cursor < count - 1 ? *cursor + 1 : 0;
    }
    complete_streaming_job(pool);
}

/* both a nonpositive starting budget and a spent positive budget reach this
 * epilogue, its native stack is eight-byte aligned until the displaced add */
[[gnu::naked]] static void on_budget_exhausted() {
    __asm__ volatile(
        "vcmp.f64 d10, #0.0\n"
        "vmrs APSR_nzcv, fpscr\n"
        "mov r1, #0\n"
        "movls r1, #1\n"
        "mov r0, r4\n"
        "bl finish_exhausted_budget\n"
        "add sp, sp, #0xC\n"
        "mov r0, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_WorkerPool_budgetExhaustedResume));
}

int worker_completion_install_hook() {
    return hook_install_pair(&budget_exit_hook, SEAM_WorkerPool_budgetExhausted, on_budget_exhausted, 0xE28DD00Cu,
                             0xE3A00000u);
}
