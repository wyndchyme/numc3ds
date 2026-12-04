#include "game_heap.h"

enum { ARENA_MUTEX_OFFSET = 0x58 };

void *game_heap_try_allocate(void *arena, u32 bytes, int alignment, u32 flags) {
    if (!arena || !bytes) {
        return nullptr;
    }
    void *mutex = static_cast<u8 *>(arena) + ARENA_MUTEX_OFFSET;
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_lock)(mutex);
    void *allocation = reinterpret_cast<void *(*)(void *, u32, int, u32, int, int)>(SEAM_GameHeap_tryAllocate)(
        arena, bytes, alignment, flags, 0, 0);
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_unlock)(mutex);
    return allocation;
}

void *game_heap_try_allocate_default(u32 bytes, int alignment, u32 flags) {
    const auto *heaps = reinterpret_cast<const GameHeapStateView *>(SEAM_GameHeap_state);
    if (heaps->force_system) {
        return game_heap_try_allocate(heaps->system, bytes, alignment, flags);
    }
    void *allocation = game_heap_try_allocate(heaps->linear, bytes, alignment, flags);
    if (!allocation && bytes <= 0x2800) {
        allocation = game_heap_try_allocate(heaps->small_graphics, bytes, alignment, flags);
    }
    return allocation ? allocation : game_heap_try_allocate(heaps->graphics, bytes, alignment, flags);
}
