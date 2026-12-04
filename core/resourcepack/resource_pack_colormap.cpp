#include "resource_pack_colormap.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../world/chunk/level_chunk_storage.h"

#include <3ds.h>
#include <atomic>

enum { CHUNK_BIOME_COLOR_STATE = 0x44 };
inline constexpr u32 rebuilding = ~0u;

constinit static NuMC3DS_Hook decode_hook{}, palette_hook{}, chunk_hook{};
constinit static std::atomic<u32> palette_generation{1};
constinit static bool refresh_pending{};

/* native RGBA8 3DST bytes are ABGR, keep the palette converter's RGB8 path and
   its native untile, vertical flip, and final channel swap. r4 advances one pixel */
[[gnu::naked]] static void decode_rgba() {
    __asm__ volatile(
        "ldrb r1, [r4, #3]\n"
        "ldrb r2, [r4, #1]\n"
        "ldrb r3, [r4, #2]\n"
        "add r4, r4, #4\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Colormap_decodeRgbaResume));
}

static void load_palettes(void *game) {
    reinterpret_cast<void (*)(void *)>(palette_hook.trampoline)(game);
    palette_generation.fetch_add(1, std::memory_order_release);
    refresh_pending = false;
}

void resource_pack_colormap_textures_changed() {
    refresh_pending = true;
}

void resource_pack_colormap_refresh(void *game) {
    if (refresh_pending) {
        reinterpret_cast<void (*)(void *)>(SEAM_MinecraftGame_loadColorLookupPalettes)(game);
    }
}

static void ensure_chunk_colors(void *chunk, void *source) {
    auto *cached = level_chunk_biome_color_generation(chunk);
    const u32 generation = palette_generation.load(std::memory_order_acquire);
    if (cached) {
        for (;;) {
            u32 previous = cached->load(std::memory_order_acquire);
            if (previous == generation) {
                break;
            }
            if (previous == rebuilding) {
                svcSleepThread(0);
                continue;
            }
            if (!cached->compare_exchange_weak(previous, rebuilding, std::memory_order_acq_rel,
                                               std::memory_order_acquire)) {
                continue;
            }
            *reinterpret_cast<u32 *>(static_cast<u8 *>(chunk) + CHUNK_BIOME_COLOR_STATE) = 0;
            reinterpret_cast<void (*)(void *, void *)>(chunk_hook.trampoline)(chunk, source);
            cached->store(generation, std::memory_order_release);
            return;
        }
    }
    reinterpret_cast<void (*)(void *, void *)>(chunk_hook.trampoline)(chunk, source);
}

int resource_pack_colormap_install() {
    int result = hook_install_pair(&decode_hook, SEAM_Colormap_decodeRgbaHook, decode_rgba, 0xE5D41002u, 0xE4D42001u);
    if (!result) {
        result = hook_install_pair(&palette_hook, SEAM_MinecraftGame_loadColorLookupPalettes, load_palettes,
                                   0xE92D4FF0u, 0xE24DD01Cu);
    }
    if (!result) {
        result = hook_install_pair(&chunk_hook, SEAM_LevelChunk_ensureBiomeColors, ensure_chunk_colors, 0xE92D41F0u,
                                   0xE1A04000u);
    }
    return result;
}
