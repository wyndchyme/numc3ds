#include <memory>
#include "runtime/atomic_transition.h"
#include <atomic>
#include "../../util/secure_zero.h"
#include "invite_control_worker.h"
#include "../../../diagnostics/network/invites_trace.h"
#include "../../runtime/sdk_thread.h"
#include "../../runtime/worker_signal.h"

enum { CONTROL_IDLE, CONTROL_RESERVED, CONTROL_QUEUED, CONTROL_RUNNING, CONTROL_DONE, CONTROL_FAILED };
struct ControlWorker {
    SdkThread thread;
    WorkerSignal signal;
    std::atomic<u32> state;
    std::atomic<u32> failed;
    int success;
    InviteControlRequest request;
    InviteControlReply reply;
};

constinit static std::atomic<ControlWorker *> worker{};

static void clear_credentials(ControlWorker *context) {
    secure_zero(&context->request, offsetof(InviteControlRequest, cancel));
    std::atomic_store_explicit(&context->request.cancel, 0, std::memory_order_relaxed);
    secure_zero(&context->reply, sizeof(context->reply));
}

static void execute(void *argument) {
    ControlWorker *context = static_cast<ControlWorker *>(argument);
    for (;;) {
        if (!numc3ds::try_transition(context->state, CONTROL_QUEUED, CONTROL_RUNNING, std::memory_order_acq_rel,
                                     std::memory_order_acquire)) {
            if (context->failed.load(std::memory_order_seq_cst)) {
                if (numc3ds::try_transition(context->state, CONTROL_IDLE, CONTROL_FAILED, std::memory_order_acq_rel,
                                            std::memory_order_acquire) ||
                    context->state.load(std::memory_order_seq_cst) == CONTROL_FAILED ||
                    context->state.load(std::memory_order_seq_cst) == CONTROL_DONE) {
                    https_client_close();
                    return;
                }
                continue;
            }
            if (!worker_signal_wait(&context->signal, -1)) {
                context->failed.store(1, std::memory_order_seq_cst);
            }
            continue;
        }

        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_invite_control(context->request.operation, 0, 0, 0, 0, 0, 0, 0, false));
        context->success = !context->failed.load(std::memory_order_seq_cst) &&
                           !context->request.cancel.load(std::memory_order_seq_cst) &&
                           invite_coordinator_request(&context->request, &context->reply);
        DIAGNOSTIC_IF_ENABLED(
            NET_LOG_INFO,
            diagnostic_invite_control(context->request.operation, 1, context->success, context->reply.http_status,
                                      context->reply.https_result, context->reply.platform_error,
                                      context->reply.tls_error, context->reply.https_operation,
                                      context->reply.relay_dns_failed));
        if (context->failed.load(std::memory_order_seq_cst) ||
            context->request.cancel.load(std::memory_order_seq_cst) || context->request.operation == INVITE_CLOSE ||
            context->request.operation == INVITE_LEAVE) {
            https_client_close();
        }

        context->state.store(CONTROL_DONE, std::memory_order_seq_cst);
    }
}

static int initialize() {
    if (worker.load(std::memory_order_seq_cst)) {
        return 1;
    }
    ControlWorker *created = static_cast<ControlWorker *>(s->host.heap_alloc(sizeof(*created)));
    if (!created) {
        return 0;
    }
    std::construct_at(created);
    if (!worker_signal_init(&created->signal) ||
        !sdk_thread_start(&created->thread, &s->host, execute, created, 32768, 0x32, SDK_THREAD_BACKGROUND_CORE)) {
        worker_signal_close(&created->signal);
        s->host.heap_free(created);
        return 0;
    }
    worker.store(created, std::memory_order_seq_cst);
    return 1;
}

int invite_control_worker_submit(const InviteControlRequest *request) {
    if (!request || !initialize()) {
        return 0;
    }
    auto *context = worker.load(std::memory_order_seq_cst);
    if (context->failed.load(std::memory_order_seq_cst) ||
        !numc3ds::try_transition(context->state, CONTROL_IDLE, CONTROL_RESERVED, std::memory_order_acq_rel,
                                 std::memory_order_acquire)) {
        return 0;
    }
    if (context->failed.load(std::memory_order_seq_cst)) {
        std::atomic_store_explicit(&context->state, CONTROL_FAILED, std::memory_order_release);
        return 0;
    }
    cp(&context->request, request, offsetof(InviteControlRequest, cancel));
    zero(&context->reply, sizeof(context->reply));
    context->reply.https_result = HTTPS_PLATFORM_ERROR;
    context->request.cancel.store(0, std::memory_order_seq_cst);
    context->success = 0;

    context->state.store(CONTROL_QUEUED, std::memory_order_seq_cst);
    if (!worker_signal_notify(&context->signal)) {
        context->request.cancel.store(1, std::memory_order_seq_cst);
        context->failed.store(1, std::memory_order_seq_cst);
    }
    return 1;
}

int invite_control_worker_poll(InviteControlReply *reply) {
    auto *context = worker.load(std::memory_order_seq_cst);
    if (!context || !reply) {
        return 0;
    }
    if (context->state.load(std::memory_order_seq_cst) == CONTROL_FAILED) {
        zero(reply, sizeof(*reply));
        reply->https_result = HTTPS_PLATFORM_ERROR;
        clear_credentials(context);
        return -1;
    }
    if (context->state.load(std::memory_order_seq_cst) != CONTROL_DONE) {
        return 0;
    }

    cp(reply, &context->reply, sizeof(*reply));
    int result = context->success ? 1 : -1;
    clear_credentials(context);

    context->state.store(CONTROL_IDLE, std::memory_order_seq_cst);
    return result;
}

void invite_control_worker_cancel() {
    if (auto *context = worker.load(std::memory_order_seq_cst)) {
        context->request.cancel.store(1, std::memory_order_seq_cst);

        worker_signal_notify(&context->signal);
    }
}
