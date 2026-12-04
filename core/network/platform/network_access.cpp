#include "runtime/atomic_transition.h"
#include <atomic>
#include "../../seams.h"
#include "../../../diagnostics/progress_trace.h"
#include "network_access.h"
#include "connection_config.h"
#include "../../runtime/worker_signal.h"

constinit static WorkerSignal connect_signal{};
constinit static u32 config[128]{};
constinit static u32 last_check{};
constinit static u32 last_attempt{};
constinit static std::atomic<s32> error{};
constinit static int initialized{};
constinit static int checked{};
constinit static int attempted{};
static std::atomic<int> state = DATAGRAM_WOULD_BLOCK;
constinit static std::atomic<u32> access_locked{};
constinit static std::atomic<u32> release_requested{};

static void release_owned();

static int failed(s32 result) {
    progress_trace("wifi", "failed", "", 0, 0, result);
    error.store(result, std::memory_order_seq_cst);
    state.store(DATAGRAM_PLATFORM_ERROR, std::memory_order_seq_cst);
    return state.load(std::memory_order_seq_cst);
}

static int update_owned(u32 now) {
    s32 result;
    if (checked && static_cast<u32>(now - last_check) < 250u) {
        return state.load(std::memory_order_seq_cst);
    }
    checked = 1;
    last_check = now;
    if (!initialized) {
        if (attempted && static_cast<u32>(now - last_attempt) < 5000u) {
            return state.load(std::memory_order_seq_cst);
        }
        attempted = 1;
        last_attempt = now;
        progress_trace("wifi", "initialize", "", 0, 0, 0);
        progress_trace_flush();
        result = reinterpret_cast<s32 (*)()>(SEAM_nn_ac_Initialize)();
        progress_trace("wifi", "initialize-result", "", 0, 0, result);
        if (result < 0 && static_cast<u32>(result) != 0xD8A09FF9u) {
            return failed(result);
        }
        initialized = 1;
        attempted = 0;
    }
    if (connect_signal.handle) {
        result = reinterpret_cast<s32 (*)()>(SEAM_nn_ac_GetConnectResult)();
        if (static_cast<u32>(result) == 0xE1209C46u) {
            state.store(DATAGRAM_WOULD_BLOCK, std::memory_order_seq_cst);
            return state.load(std::memory_order_seq_cst);
        }
        worker_signal_close(&connect_signal);
        connect_signal.handle = 0;
        last_attempt = now;
        if (result < 0) {
            return failed(result);
        }
    }
    if (reinterpret_cast<int (*)()>(SEAM_nn_ac_IsConnected)()) {
        if (state.load(std::memory_order_seq_cst) != DATAGRAM_OK) {
            progress_trace("wifi", "connected", "", 0, 0, 0);
            progress_trace_flush();
        }
        error.store(0, std::memory_order_seq_cst);
        attempted = 0;
        state.store(DATAGRAM_OK, std::memory_order_seq_cst);
        return state.load(std::memory_order_seq_cst);
    }
    if (attempted && static_cast<u32>(now - last_attempt) < 5000u) {
        return state.load(std::memory_order_seq_cst);
    }
    attempted = 1;
    last_attempt = now;
    progress_trace("wifi", "configure", "", 0, 0, 0);
    result = reinterpret_cast<s32 (*)(void *)>(SEAM_nn_ac_CreateDefaultConfig)(config);
    if (result < 0) {
        return failed(result);
    }
    result = connection_configure_eula(config);
    if (result < 0) {
        return failed(result);
    }
    result = worker_signal_init(&connect_signal) ? 0 : DATAGRAM_PLATFORM_ERROR;
    if (result < 0) {
        connect_signal.handle = 0;
        return failed(result);
    }
    progress_trace("wifi", "connect-async", "", connect_signal.handle, 0, 0);
    progress_trace_flush();
    // Submit the independent-server configuration through the SDK's infrastructure connection path
    result = reinterpret_cast<s32 (*)(void *, void *)>(SEAM_nn_ac_connectWithConfigAsync)(config, &connect_signal.handle);
    progress_trace("wifi", "connect-async-result", "", connect_signal.handle, 0, result);
    if (result < 0) {
        worker_signal_close(&connect_signal);
        connect_signal.handle = 0;
        return failed(result);
    }
    error.store(0, std::memory_order_seq_cst);
    state.store(DATAGRAM_WOULD_BLOCK, std::memory_order_seq_cst);
    return state.load(std::memory_order_seq_cst);
}

int network_access_update(u32 now) {
    if (!numc3ds::try_transition(access_locked, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return std::atomic_load_explicit(&state, std::memory_order_acquire);
    }
    if (std::atomic_exchange_explicit(&release_requested, 0, std::memory_order_acq_rel)) {
        release_owned();
    }
    int result = update_owned(now);
    if (std::atomic_exchange_explicit(&release_requested, 0, std::memory_order_acq_rel)) {
        release_owned();
        result = DATAGRAM_WOULD_BLOCK;
    }
    std::atomic_store_explicit(&access_locked, 0, std::memory_order_release);
    return result;
}

s32 network_access_error() {
    return error.load(std::memory_order_seq_cst);
}
static void release_owned() {
    if (connect_signal.handle) {
        worker_signal_close(&connect_signal);
        connect_signal.handle = 0;
    }
    if (initialized) {
        reinterpret_cast<s32 (*)()>(SEAM_nn_ac_Finalize)();
        initialized = 0;
    }
    checked = 0;
    attempted = 0;
    error.store(0, std::memory_order_seq_cst);
    state.store(DATAGRAM_WOULD_BLOCK, std::memory_order_seq_cst);
}
void network_access_release() {
    std::atomic_exchange_explicit(&release_requested, 1, std::memory_order_acq_rel);
    if (numc3ds::try_transition(access_locked, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        std::atomic_exchange_explicit(&release_requested, 0, std::memory_order_acq_rel);
        release_owned();
        std::atomic_store_explicit(&access_locked, 0, std::memory_order_release);
    }
}

const char *network_access_status() {
    if (state.load(std::memory_order_seq_cst) == DATAGRAM_OK) {
        return "";
    }
    if (state.load(std::memory_order_seq_cst) == DATAGRAM_PLATFORM_ERROR) {
        return "Wi-Fi connection failed";
    }
    return "Connecting to Wi-Fi...";
}
