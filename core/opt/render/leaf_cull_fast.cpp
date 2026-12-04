#include "game_views.h"
#include "leaf_cull_fast.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../hook_manager.h"
#include "../../render/render_chunk_dirty.h"
#include "../../render/foliage_lighting.h"

using s8 = signed char;

constinit static NuMC3DS_Hook graphics_mode_hook{};
constinit static NuMC3DS_Hook far_alpha_queue_hook{};
constinit static NuMC3DS_Hook far_seasonal_queue_hook{};
constinit static NuMC3DS_Hook far_biome_alpha_hook{};
constinit static NuMC3DS_Hook option_set_hook{};
constinit static void *s_options_ptr{};
static s8 last_transparency = -1;
[[gnu::used]] static volatile int current_transparent_leaves asm("current_transparent_leaves") = 1;

static int read_leaf_options(int *fancy) {
    if (s && s != reinterpret_cast<State *>(0xFFFFFFFFu) && s->magic == MAGIC && s->host.minecraft_game) {
        using GetOptionsFn = void *(*)(void *);
        s_options_ptr = reinterpret_cast<GetOptionsFn>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    }
    if (!s_options_ptr) {
        return 0;
    }
    *fancy = static_cast<OptionsView *>(s_options_ptr)->transparent_leaves != 0;
    return 1;
}

int leaf_transparency_enabled() {
    int fancy;
    if (read_leaf_options(&fancy)) {
        return fancy;
    }
    return 1;
}

static void apply_leaf_graphics_mode(int fancy) {
    void *mLeaves = *reinterpret_cast<void **>(SEAM_LeavesBlock_mLeaves);
    void *mLeaves2 = *reinterpret_cast<void **>(SEAM_LeavesBlock_mLeaves2);
    using leaf_mode_fn = void (*)(void *, int, int, int);
    int mode = fancy ? 1 : 0;
    int graphics = s_options_ptr ? static_cast<OptionsView *>(s_options_ptr)->fancy_graphics != 0 : 1;
    if (mLeaves) {
        reinterpret_cast<leaf_mode_fn>(SEAM_LeavesBlock_setGraphicsMode)(mLeaves, graphics, 0, mode);
    }
    if (mLeaves2) {
        reinterpret_cast<leaf_mode_fn>(SEAM_LeavesBlock_setGraphicsMode)(mLeaves2, graphics, 0, mode);
    }
}

static void rebuild_leaf_meshes() {
    if (s && s->magic == MAGIC && s->host.minecraft_game) {
        render_chunk_dirty_all(static_cast<MinecraftGameView *>(s->host.minecraft_game)->level_renderer);
    }
}

void leaf_set_graphics_mode(int fancy) {
    fancy = fancy != 0;
    current_transparent_leaves = fancy;
    last_transparency = static_cast<s8>(fancy);
    if (s_options_ptr) {
        static_cast<OptionsView *>(s_options_ptr)->transparent_leaves = static_cast<s8>(fancy);
    }
    apply_leaf_graphics_mode(fancy);
    rebuild_leaf_meshes();
}

void leaf_refresh_graphics_mode(int force) {
    int fancy;
    if (!read_leaf_options(&fancy)) {
        return;
    }
    if (force || fancy != static_cast<int>(last_transparency)) {
        leaf_set_graphics_mode(fancy);
    }
}

static void on_set_option_byte(void *options, const void *option, int value) {
    int changes_fancy = option == reinterpret_cast<const void *>(SEAM_Options_transparentLeaves);
    int previous_fancy = static_cast<OptionsView *>(options)->transparent_leaves != 0;
    if (changes_fancy) {
        s_options_ptr = options;
    }
    reinterpret_cast<void (*)(void *, const void *, int)>(option_set_hook.trampoline)(options, option, value);
    if (changes_fancy && previous_fancy != (value != 0)) {
        leaf_set_graphics_mode(static_cast<OptionsView *>(options)->transparent_leaves);
    }
}

static void on_call_on_graphics_mode_changed(int fancy_graphics, int param1, int transparent_leaves) {
    current_transparent_leaves = transparent_leaves != 0;
    reinterpret_cast<void (*)(int, int, int)>(graphics_mode_hook.trampoline)(fancy_graphics, param1,
                                                                             transparent_leaves);
}

/* Near/far seasonal slots 6/11 share merged mesh 8. alpha slots 3/12 share mesh 0, fancy keeps both on their
   matching near materials */
/* entry: r5 points to the renderer's material queues and SP addresses the queued batch, return r0 = selected
   material queue and r1 = batch, preserves SP and r2-r12/lr, clobbering flags */
[[gnu::naked]] static void queue_far_seasonal() {
    __asm__ volatile(
        "mov r1, sp\n"
        "ldr r0, =current_transparent_leaves\n"
        "ldr r0, [r0]\n"
        "cmp r0, #0\n"
        "addeq r0, r5, #0xc0\n"
        "addne r0, r5, #0x84\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelRendererCamera_farSeasonalQueueResume));
}

/* entry: r5 points to the renderer's material queues and SP addresses the queued batch, return r0 = selected
   material queue and r1 = batch, preserves SP and r2-r12/lr, clobbering flags */
[[gnu::naked]] static void queue_far_alpha() {
    __asm__ volatile(
        "mov r1, sp\n"
        "ldr r0, =current_transparent_leaves\n"
        "ldr r0, [r0]\n"
        "cmp r0, #0\n"
        "addeq r0, r5, #0xcc\n"
        "addne r0, r5, #0x60\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelRendererCamera_farAlphaQueueResume));
}

[[gnu::used, gnu::noinline]] static void draw_far_biome_alpha(void *chunk, const u32 *pass,
                                                              double time) asm("draw_far_biome_alpha");
[[gnu::used, gnu::noinline]] static void draw_far_biome_alpha(void *chunk, const u32 *pass, double time) {
    u32 alpha_pass[3] = {pass[0], 4, pass[2]};
    reinterpret_cast<void (*)(void *, const u32 *, double)>(SEAM_RenderChunk_drawLayer)(chunk, alpha_pass, time);
}

/* far opaque batches include mesh 5, used by nonseasonal transparent leaves, keep the opaque meshes 1/2/3 and draw
   the alpha meshes with pass 4 */
/* entry: r7 = RenderChunk, r4 = pass descriptor, d8 = time
   opaque path restores d0 = d8 and [SP] = r5/r6. alpha path calls draw w/ r0/r1/d0 and skips the opaque batch
   keeps SP + callee saved regs, flags and caller saved core/VFP are volatile */
[[gnu::naked]] static void draw_far_biome() {
    __asm__ volatile(
        "ldr r0, =current_transparent_leaves\n"
        "ldr r0, [r0]\n"
        "cmp r0, #0\n"
        "beq 1f\n"
        "mov r0, r7\n"
        "mov r1, r4\n"
        "vmov.f64 d0, d8\n"
        "bl draw_far_biome_alpha\n"
        "ldr pc, =%c0\n"
        "1: vmov.f64 d0, d8\n"
        "stm sp, {r5, r6}\n"
        "ldr pc, =%c1\n"
        :
        : "i"(SEAM_RenderChunk_farBiomeAlphaEnd), "i"(SEAM_RenderChunk_farBiomeAlphaResume));
}

int leaf_cull_fast_install_hook() {
    int result = foliage_lighting_install();
    if (result) {
        return result;
    }
    graphics_mode_hook.target = SEAM_Block_DEPRECATEDcallOnGraphicsModeChanged;
    graphics_mode_hook.replacement = reinterpret_cast<u32>(on_call_on_graphics_mode_changed);
    graphics_mode_hook.expected[0] = 0xE92D41F0u;
    graphics_mode_hook.expected[1] = 0xE1A06002u;
    if (s->host.install_hook(&graphics_mode_hook)) {
        return -66;
    }

    result = hook_install_pair(&far_alpha_queue_hook, SEAM_LevelRendererCamera_farAlphaQueueHook, queue_far_alpha,
                               0xE1A0100Du, 0xE28500CCu);
    if (result) {
        return result;
    }

    result = hook_install_pair(&far_seasonal_queue_hook, SEAM_LevelRendererCamera_farSeasonalQueueHook,
                               queue_far_seasonal, 0xE1A0100Du, 0xE28500C0u);
    if (result) {
        return result;
    }

    result = hook_install_pair(&far_biome_alpha_hook, SEAM_RenderChunk_farBiomeAlphaHook, draw_far_biome, 0xEEB00B48u,
                               0xE88D0060u);
    if (result) {
        return result;
    }

    result = hook_install_pair(&option_set_hook, SEAM_Options_setByte, on_set_option_byte, 0xE92D4030u, 0xE1A04000u);
    if (result) {
        return result;
    }
    leaf_refresh_graphics_mode(1);

    return 0;
}
