#include <3ds.h>
#include <sys/lock.h>
#include "../seams.h"

static_assert(sizeof(_LOCK_T) == sizeof(LightLock));
static_assert(sizeof(_LOCK_RECURSIVE_T) == sizeof(RecursiveLock));
static_assert(offsetof(_LOCK_RECURSIVE_T, thread_tag) == offsetof(RecursiveLock, thread_tag));
static_assert(offsetof(_LOCK_RECURSIVE_T, counter) == offsetof(RecursiveLock, counter));

extern "C" {

Result __real_svcCreateAddressArbiter(Handle *out);

Result __wrap_svcCreateAddressArbiter(Handle *out) {
    // libctru can use the game's process-wide arbiter for its own lock words
    const Handle shared = *reinterpret_cast<const Handle *>(SEAM_Sdk_addressArbiter);
    if (shared) {
        *out = shared;
        return 0;
    }
    return __real_svcCreateAddressArbiter(out);
}

void __syscall_lock_acquire(_LOCK_T *lock) {
    LightLock_Lock(lock);
}

void __syscall_lock_release(_LOCK_T *lock) {
    LightLock_Unlock(lock);
}

int __syscall_lock_try_acquire(_LOCK_T *lock) {
    return LightLock_TryLock(lock);
}

void __syscall_lock_acquire_recursive(_LOCK_RECURSIVE_T *lock) {
    RecursiveLock_Lock(reinterpret_cast<RecursiveLock *>(lock));
}

void __syscall_lock_release_recursive(_LOCK_RECURSIVE_T *lock) {
    RecursiveLock_Unlock(reinterpret_cast<RecursiveLock *>(lock));
}

int __syscall_lock_try_acquire_recursive(_LOCK_RECURSIVE_T *lock) {
    return RecursiveLock_TryLock(reinterpret_cast<RecursiveLock *>(lock));
}
}
