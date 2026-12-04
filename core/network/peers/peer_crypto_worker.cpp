#include <memory>
#include "runtime/atomic_transition.h"
#include <atomic>
#include "peer_crypto_worker.h"
#include "../../runtime/sdk_thread.h"
#include "../../runtime/worker_signal.h"
#include "../../../diagnostics/network_performance.h"

enum { CRYPTO_IDLE, CRYPTO_QUEUED, CRYPTO_RUNNING, CRYPTO_DONE, CRYPTO_WORKER_SLOTS = 64 };

struct CryptoWorker {
    SdkThread thread;
    WorkerSignal signal;
    std::atomic<PeerCryptoJob *> jobs[CRYPTO_WORKER_SLOTS];
    std::atomic<u32> failed;
    std::atomic<u32> admission;
};

constinit static std::atomic<CryptoWorker *> worker{};

static void execute(void *argument) {
    CryptoWorker *context = static_cast<CryptoWorker *>(argument);
    for (;;) {
        int progressed = 0;
        for (u32 index = 0; index < CRYPTO_WORKER_SLOTS; index++) {
            PeerCryptoJob *job = std::atomic_load_explicit(&context->jobs[index], std::memory_order_acquire);
            if (!job) {
                continue;
            }

            if (!context->failed.load(std::memory_order_seq_cst) && job->stream_turn &&
                job->stream_turn->load(std::memory_order_seq_cst) != job->sequence) {
                continue;
            }
            u32 state = job->state.load(std::memory_order_seq_cst);
            if (state == CRYPTO_QUEUED &&
                !numc3ds::try_transition(job->state, CRYPTO_QUEUED, CRYPTO_RUNNING, std::memory_order_acq_rel,
                                         std::memory_order_acquire)) {
                continue;
            }
            if (state != CRYPTO_QUEUED && state != CRYPTO_RUNNING) {
                continue;
            }
            u32 started = network_performance_begin();
            int result = context->failed.load(std::memory_order_seq_cst) ? -1 : peer_crypto_job_step(job);
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, network_performance_worker_record(job->encrypt, started));
            progressed = 1;
            if (result) {
                job->result = result > 0 ? 0 : 2;
                if (job->stream_turn) {
                    job->stream_turn->store(job->sequence + 1, std::memory_order_seq_cst);
                }
                std::atomic_store_explicit(&context->jobs[index], nullptr, std::memory_order_release);
                /* publishing hands the job back to its submitter, which may free it right away */
                std::atomic_store_explicit(&job->state, CRYPTO_DONE, std::memory_order_release);
            }
        }
        if (!progressed) {
            if (context->failed.load(std::memory_order_seq_cst)) {
                if (!numc3ds::try_transition(context->admission, 0, 1, std::memory_order_acq_rel,
                                             std::memory_order_acquire)) {
                    continue;
                }
                int pending = 0;
                for (u32 index = 0; index < CRYPTO_WORKER_SLOTS; index++) {
                    pending |= std::atomic_load_explicit(&context->jobs[index], std::memory_order_acquire) != nullptr;
                }
                std::atomic_store_explicit(&context->admission, 0, std::memory_order_release);
                if (!pending) {
                    return;
                }
                continue;
            }
            if (!worker_signal_wait(&context->signal, -1)) {
                context->failed.store(1, std::memory_order_seq_cst);
            }
        }
    }
}

static int initialize() {
    if (auto *context = worker.load(std::memory_order_seq_cst)) {
        return !context->failed.load(std::memory_order_seq_cst);
    }
    CryptoWorker *created = static_cast<CryptoWorker *>(s->host.heap_alloc(sizeof(*created)));
    if (!created) {
        return 0;
    }
    std::construct_at(created);
    if (!worker_signal_init(&created->signal) ||
        !sdk_thread_start(&created->thread, &s->host, execute, created, 16384, 0x31, SDK_THREAD_BACKGROUND_CORE)) {
        worker_signal_close(&created->signal);
        s->host.heap_free(created);
        return 0;
    }
    worker.store(created, std::memory_order_seq_cst);
    return 1;
}

int peer_crypto_worker_submit(PeerCryptoJob *job) {
    if (!job || job->worker_slot || job->state.load(std::memory_order_seq_cst) != CRYPTO_IDLE || !initialize()) {
        return 0;
    }
    auto *context = worker.load(std::memory_order_seq_cst);
    if (!numc3ds::try_transition(context->admission, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return 0;
    }
    if (context->failed.load(std::memory_order_seq_cst)) {
        std::atomic_store_explicit(&context->admission, 0, std::memory_order_release);
        return 0;
    }
    job->cancelled.store(0, std::memory_order_seq_cst);
    job->position = 0;
    job->initialized = 0;
    job->result = 2;
    job->state.store(CRYPTO_QUEUED, std::memory_order_seq_cst);
    for (u32 index = 0; index < CRYPTO_WORKER_SLOTS; index++) {
        job->worker_slot = index + 1;
        if (!numc3ds::try_transition(context->jobs[index], nullptr, job, std::memory_order_acq_rel,
                                     std::memory_order_acquire)) {
            continue;
        }
        if (!worker_signal_notify(&context->signal)) {
            job->cancelled.store(1, std::memory_order_seq_cst);
            context->failed.store(1, std::memory_order_seq_cst);
        }
        std::atomic_store_explicit(&context->admission, 0, std::memory_order_release);
        return 1;
    }
    job->worker_slot = 0;
    job->state.store(CRYPTO_IDLE, std::memory_order_seq_cst);
    std::atomic_store_explicit(&context->admission, 0, std::memory_order_release);
    return 0;
}

int peer_crypto_worker_finished(const PeerCryptoJob *job) {
    if (!job || !job->worker_slot) {
        return 1;
    }
    if (std::atomic_load_explicit(&job->state, std::memory_order_acquire) != CRYPTO_DONE) {
        return 0;
    }

    return 1;
}

void peer_crypto_worker_cancel(PeerCryptoJob *job) {
    if (job && job->worker_slot) {
        auto *context = worker.load(std::memory_order_seq_cst);
        job->cancelled.store(1, std::memory_order_seq_cst);

        worker_signal_notify(&context->signal);
    }
}

int peer_crypto_worker_release(PeerCryptoJob *job) {
    if (!job || !peer_crypto_worker_finished(job)) {
        return 0;
    }
    if (job->worker_slot) {
        job->worker_slot = 0;
        job->state.store(CRYPTO_IDLE, std::memory_order_seq_cst);
    }
    return 1;
}
