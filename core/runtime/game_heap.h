#ifndef NUMC3DS_GAME_HEAP_H
#define NUMC3DS_GAME_HEAP_H

#include "../rt.h"

struct GameHeapStateView {
    u8 emergency_in_use;
    u8 force_system;
    u8 reserved02[2];
    void *emergency;
    void *system;
    void *unused;
    void *linear;
    void *graphics;
    void *small_graphics;
};

static_assert(offsetof(GameHeapStateView, linear) == 0x10, "GameHeapStateView.linear");
static_assert(offsetof(GameHeapStateView, graphics) == 0x14, "GameHeapStateView.graphics");
static_assert(offsetof(GameHeapStateView, small_graphics) == 0x18, "GameHeapStateView.small_graphics");
static_assert(sizeof(GameHeapStateView) == 0x1C, "GameHeapStateView size");

/* returns null on exhaustion, free through the game's owning-heap deallocator */
void *game_heap_try_allocate(void *arena, u32 bytes, int alignment, u32 flags);
void *game_heap_try_allocate_default(u32 bytes, int alignment, u32 flags);

#endif
