#include "update_service.h"
#include "update_download.h"
#include "update_install.h"
#include "../runtime/sdk_thread.h"
#include "../state.h"
#include "../../diagnostics/progress_trace.h"
#include "numc3ds_build.h"

namespace {
struct UpdateJob {
    UpdateManifest manifest;
    u8 *verify_buffer;
    u8 document[UpdateManifestLimit + 1];
};

constinit std::atomic<UpdateState> phase{UpdateState::Idle};
constinit UpdateInstallProgress progress{};
constinit SdkThread thread{};
constinit UpdateJob *job{};
constinit char failure[256]{};

void finish(UpdateState state) {
    if (state == UpdateState::Error) {
        progress_trace("update", failure, "", 0, 0, 0);
        progress_trace_flush();
    }
    phase.store(state, std::memory_order_release);
}

bool joined() {
    return !thread.task || sdk_thread_join(&thread, 0) == 1;
}

void check(void *context) {
    auto &current = *static_cast<UpdateJob *>(context);
    HttpsResponse response{};
    response.bytes = current.document;
    response.capacity = sizeof(current.document);
    const bool downloaded = update_download(UpdateManifestUrl, response, 20000, failure, sizeof(failure));
    UpdateState result = UpdateState::Error;
    if (downloaded && update_manifest_parse(current.manifest, current.document, response.length)) {
        if (current.manifest.build <= NUMC3DS_BUILD_NUMBER) {
            result = UpdateState::Current;
        } else if (!current.manifest.base_build || current.manifest.base_build == NUMC3DS_BUILD_NUMBER) {
            result = UpdateState::Available;
        } else {
            copy_text_checked(failure, sizeof(failure), "This update requires build ");
            append_u32_checked(failure, sizeof(failure), current.manifest.base_build);
        }
    } else if (downloaded) {
        copy_text_checked(failure, sizeof(failure), "The update manifest is invalid or has an invalid signature.");
    }
    finish(result);
}

void install(void *context) {
    auto &current = *static_cast<UpdateJob *>(context);
    const auto result = update_install(current.manifest, progress, current.verify_buffer,
                                       current.verify_buffer ? UpdateVerifyBufferBytes : 0, failure, sizeof(failure));
    finish(result == UpdateInstallResult::Complete ? UpdateState::Restart :
           result == UpdateInstallResult::RollbackFailed ? UpdateState::Recovery : UpdateState::Error);
}
}

bool update_check() {
    if (update_state() != UpdateState::Idle || !joined()) {
        return false;
    }
    if (!job) {
        job = static_cast<UpdateJob *>(s->host.heap_alloc(sizeof(UpdateJob)));
        if (!job) {
            copy_text_checked(failure, sizeof(failure), "There is not enough memory to check for updates.");
            finish(UpdateState::Error);
            return false;
        }
        job->verify_buffer = nullptr;
    }
    zero(&job->manifest, sizeof(job->manifest));
    phase.store(UpdateState::Checking, std::memory_order_release);
    if (!sdk_thread_start(&thread, &s->host, check, job, 65536, 0x32, SDK_THREAD_BACKGROUND_CORE)) {
        copy_text_checked(failure, sizeof(failure), "Could not start the update check.");
        finish(UpdateState::Error);
        return false;
    }
    return true;
}

bool update_accept() {
    if (update_state() != UpdateState::Available || !joined()) {
        return false;
    }
    /* allocated here on the main thread and freed in update_dismiss; without it the installer hashes in 8 KB reads */
    if (!job->verify_buffer) {
        job->verify_buffer = static_cast<u8 *>(s->host.heap_alloc(UpdateVerifyBufferBytes));
    }
    progress.percent.store(0, std::memory_order_relaxed);
    progress.step.store(UpdateInstallStep::Verifying, std::memory_order_relaxed);
    phase.store(UpdateState::Installing, std::memory_order_release);
    if (!sdk_thread_start(&thread, &s->host, install, job, 65536, 0x32, SDK_THREAD_BACKGROUND_CORE)) {
        copy_text_checked(failure, sizeof(failure), "Could not start the update installer.");
        finish(UpdateState::Error);
        return false;
    }
    return true;
}

void update_dismiss() {
    const auto state = update_state();
    if ((state == UpdateState::Available || state == UpdateState::Current || state == UpdateState::Error ||
         state == UpdateState::Recovery) && joined()) {
        if (job) {
            if (job->verify_buffer) {
                s->host.heap_free(job->verify_buffer);
            }
            s->host.heap_free(job);
            job = nullptr;
        }
        phase.store(UpdateState::Idle, std::memory_order_release);
    }
}

UpdateState update_state() { return phase.load(std::memory_order_acquire); }
u32 update_progress() { return progress.percent.load(std::memory_order_relaxed); }
UpdateInstallStep update_install_step() { return progress.step.load(std::memory_order_relaxed); }
const char *update_notes() { return job ? job->manifest.notes : ""; }
const char *update_error() { return failure; }
