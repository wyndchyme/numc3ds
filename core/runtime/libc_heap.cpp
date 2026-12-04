#include <cerrno>
#include <malloc.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "../seams.h"
#include "game_heap.h"

struct AllocationHeader {
    void *base;
    size_t bytes;
};

void *memalign(size_t alignment, size_t bytes) {
    if (!bytes || alignment < sizeof(void *) || (alignment & (alignment - 1)) || alignment > INT32_MAX ||
        bytes > UINT32_MAX - alignment - sizeof(AllocationHeader)) {
        errno = ENOMEM;
        return nullptr;
    }
    size_t size = bytes + alignment - 1 + sizeof(AllocationHeader);
    void *base = game_heap_try_allocate_default(size, sizeof(void *), 0);
    if (!base) {
        errno = ENOMEM;
        return nullptr;
    }
    uintptr_t address = (reinterpret_cast<uintptr_t>(base) + sizeof(AllocationHeader) + alignment - 1) &
                        ~static_cast<uintptr_t>(alignment - 1);
    AllocationHeader *header = reinterpret_cast<AllocationHeader *>(address) - 1;
    *header = (AllocationHeader){.base = base, .bytes = bytes};
    return reinterpret_cast<void *>(address);
}

void *malloc(size_t bytes) {
    return memalign(8, bytes);
}

void free(void *allocation) {
    if (allocation) {
        AllocationHeader *header = static_cast<AllocationHeader *>(allocation) - 1;
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(header->base);
    }
}

void *calloc(size_t count, size_t bytes) {
    if (bytes && count > SIZE_MAX / bytes) {
        errno = ENOMEM;
        return nullptr;
    }
    void *allocation = malloc(count * bytes);
    if (allocation) {
        memset(allocation, 0, count * bytes);
    }
    return allocation;
}

void *realloc(void *allocation, size_t bytes) {
    if (!allocation) {
        return malloc(bytes);
    }
    if (!bytes) {
        free(allocation);
        return nullptr;
    }
    void *replacement = malloc(bytes);
    if (replacement) {
        AllocationHeader *header = static_cast<AllocationHeader *>(allocation) - 1;
        memcpy(replacement, allocation, header->bytes < bytes ? header->bytes : bytes);
        free(allocation);
    }
    return replacement;
}

struct _reent;
void *_malloc_r(_reent *, size_t bytes) {
    return malloc(bytes);
}
void _free_r(_reent *, void *allocation) {
    free(allocation);
}
void *_calloc_r(_reent *, size_t count, size_t bytes) {
    return calloc(count, bytes);
}
void *_realloc_r(_reent *, void *allocation, size_t bytes) {
    return realloc(allocation, bytes);
}
