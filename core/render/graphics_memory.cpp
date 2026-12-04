#include "../runtime/game_heap.h"
#include "graphics_memory.h"
#include <cstddef>
#include "../hook_manager.h"
#include "../seams.h"
#include "../../diagnostics/graphics_memory_trace.h"

enum { SMALL_GRAPHICS_LIMIT = 0x2800 };

static void *allocate_graphics(unsigned size, int selector, int alignment, unsigned flags) {
    const GameHeapStateView *heaps = reinterpret_cast<const GameHeapStateView *>(SEAM_GameHeap_state);
    if (!heaps->force_system) {
        void *allocation = nullptr;
        if (size <= SMALL_GRAPHICS_LIMIT) {
            allocation = game_heap_try_allocate(heaps->small_graphics, size, alignment, flags);
        }
        if (!allocation) {
            allocation = game_heap_try_allocate(heaps->graphics, size, alignment, flags);
        }
        if (allocation) {
            return allocation;
        }
        /* both arenas come from the same linear mapping, the native deferred GPU free finds the arena the allocation
           came from before releasing it */
        allocation = game_heap_try_allocate(heaps->linear, size, alignment, flags);
        graphics_memory_trace_allocation(size, alignment, allocation);
        if (allocation) {
            return allocation;
        }
    }
    return (reinterpret_cast<void *(*)(unsigned, int, int, unsigned)>(SEAM_Heap_alloc))(size, selector, alignment,
                                                                                        flags);
}

int graphics_memory_install() {
    return hook_manager_patch_call(SEAM_RenderDevice_graphicsAllocateCall, 0xEBF06CB1u,
                                   reinterpret_cast<u32>(allocate_graphics));
}
