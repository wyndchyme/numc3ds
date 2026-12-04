#include <atomic>
#include "pack_work_cleanup.h"
#include "../state.h"

struct Cleanup {
    Cleanup *next;
    PackWorkStep step;
    void *context;
};
constinit static Cleanup *first{}, *last{};
constinit static std::atomic_flag lock{};

static void acquire() {
    while (std::atomic_flag_test_and_set_explicit(&lock, std::memory_order_acquire)) {
        pack_work_sleep();
    }
}

int pack_work_cleanup_enqueue(PackWorkStep step, void *context) {
    Cleanup *job = static_cast<Cleanup *>(s->host.heap_alloc(sizeof(*job)));
    if (!job) {
        return 0;
    }
    job->next = nullptr;
    job->step = step;
    job->context = context;
    acquire();
    if (last) {
        last->next = job;
    } else {
        first = job;
    }
    last = job;
    std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
    return 1;
}

int pack_work_cleanup_run() {
    acquire();
    Cleanup *job = first;
    if (job) {
        first = job->next;
        if (!first) {
            last = nullptr;
        }
    }
    std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
    if (!job) {
        return 0;
    }
    while (!job->step(job->context)) {
        pack_work_sleep();
    }
    s->host.heap_free(job);
    return 1;
}
