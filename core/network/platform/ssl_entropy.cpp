#include <atomic>
#include "ssl_entropy.h"
#include "../../util/secure_zero.h"

#include <3ds.h>

enum { SSL_ENTROPY_MAX_REQUEST_BYTES = 0x00FFFFFF };
constinit static std::atomic<u32> entropy_mutex{};

static Handle service_mutex() {
    Handle current = std::atomic_load_explicit(&entropy_mutex, std::memory_order_acquire);
    if (!current) {
        Handle created;
        if (R_FAILED(svcCreateMutex(&created, false))) {
            return 0;
        }
        if (!std::atomic_compare_exchange_strong_explicit(&entropy_mutex, &current, created, std::memory_order_acq_rel,
                                                          std::memory_order_acquire)) {
            svcCloseHandle(created);
        } else {
            current = created;
        }
    }
    return current;
}

int ssl_entropy_fill(u8 *output, u32 length) {
    if (!output || !length || length > SSL_ENTROPY_MAX_REQUEST_BYTES) {
        return 0;
    }
    Handle mutex = service_mutex();
    if (!mutex || R_FAILED(svcWaitSynchronization(mutex, -1))) {
        secure_zero(output, length);
        return 0;
    }
    /* Serialize service initialization between login and HTTPS callers */
    Result result = srvInit();
    if (R_SUCCEEDED(result)) {
        result = sslcInit(0);
        if (R_SUCCEEDED(result)) {
            result = sslcGenerateRandomData(output, length);
            sslcExit();
        }
        srvExit();
    }
    Result released = svcReleaseMutex(mutex);
    if (R_FAILED(result) || R_FAILED(released)) {
        secure_zero(output, length);
        return 0;
    }
    return 1;
}
