#include "ui/vanilla/progress_screen_ui.h"
#include "../diagnostics/messages.h"
#include "seams.h"
#include "resource_lifecycle.h"
#include "resourcepack/resource_pack_startup.h"
#include "resourcepack/pack_extensions.h"
#include "external_loader.h"
#include "resourcepack/global_resources.h"
#include "resourcepack/global_resources_recovery.h"
#include "internal.h"
#include "hook_manager.h"
#include "../diagnostics/loading_timing.h"
#include "ui/vanilla/progress_tips.h"
#include "ui/components/ui_widgets.h"
#include "ui/framework/ui_background.h"
#include "ui/framework/ui_immediate_mesh_cache.h"
#include "ui/components/xp_progress_bar.h"
#include "ui/overlays/map_preview_texture.h"
#include "ui/screens/chat/chat_ui.h"
#include "ui/screens/keyboard/keyboard_ui.h"
#include "../diagnostics/load_profile.h"
#include "render/video_render_settings.h"
#include "render/terrain_occlusion.h"
#include "resourcepack/resource_pack_colormap.h"
#include "resourcepack/resource_pack_title.h"

constinit static NuMC3DS_Hook state_resource_reload{};

constinit static unsigned state_resources_ready{};
constinit static unsigned state_resource_epoch{};

unsigned resource_lifecycle_ready() {
    return state_resources_ready;
}
unsigned resource_lifecycle_epoch() {
    return state_resource_epoch;
}

using LoadClientResourcesFn = void (*)(void *, int);
using ReloadClientResourcesFn = void (*)(void *, void *, int);
using ReloadResourceTexturesFn = void (*)(void *, void *, int, u32, u64, int);
constinit static NuMC3DS_Hook client_reload{};
constinit static NuMC3DS_Hook texture_reload{};
constinit static unsigned reload_depth{};
constinit static int reload_failed{};

static void invalidate_caches() {
    terrain_occlusion_invalidate();
    ui_background_invalidate();
    ui_immediate_mesh_cache_invalidate();
    map_preview_texture_reset();
    state_resources_ready = 0;
    state_resource_epoch++;
    progress_screen_ui_invalidate_resources();
    ui_keyboard_invalidate_resources();
    chat_ui_invalidate_cache();
}

static void begin_reload() {
    if (!reload_depth++) {
        reload_failed = 0;
        reinterpret_cast<void (*)()>(SEAM_nngxWaitCmdlistDone)();
        invalidate_caches();
    }
}

static void end_reload(int success) {
    if (!success) {
        reload_failed = 1;
    }
    if (!--reload_depth && !reload_failed) {
        resource_pack_colormap_refresh(s->host.minecraft_game);
        state_resources_ready = 1;
        video_render_settings_resources_ready(s->host.minecraft_game);
        ui_keyboard_refresh_resources();
        diagnostic_message(DIAGNOSTIC_RESOURCES_READY);
    }
}

static void on_load_client_resources(void *game, int reload_existing_atlases) {
    begin_reload();
    unsigned started = load_profile_now_ms();
    resource_pack_startup_begin(game);
    load_profile_mark("packs-startup-begin", started);
    int extensions_ready = pack_extensions_ready();
    started = load_profile_now_ms();
    if (!pack_extensions_prepare(game)) {
        goto failed;
    }
    load_profile_mark("pack-extensions", started);
    started = load_profile_now_ms();
    if (!global_resources_startup(game) && pack_extensions_active()) {
        goto failed;
    }
    resource_pack_title_invalidate(game);
    load_profile_mark("global-resources", started);
    /* the native constructor has already populated geometry and the texture
       group, refresh both through its normal resource path before consumers
       create atlases, animated textures, and entity renderers */
    if (!extensions_ready && pack_extensions_active()) {
        void *manager = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game);
        reinterpret_cast<ReloadResourceTexturesFn>(SEAM_MinecraftGame_reloadResourceTextures)(game, manager, 0, 0, 0,
                                                                                              1);
    }
    started = load_profile_now_ms();
    reinterpret_cast<LoadClientResourcesFn>(state_resource_reload.trampoline)(game, reload_existing_atlases);
    load_profile_mark("native-client-resources", started);
    started = load_profile_now_ms();
    resource_pack_startup_prepare(game);
    load_profile_mark("packs-startup-prepare", started);
    global_resources_recovery_ready();
    end_reload(1);
    return;
failed:
    end_reload(0);
    external_loader_failed();
}

static void on_reload_client_resources(void *game, void *manager, int full) {
    begin_reload();
    reinterpret_cast<ReloadClientResourcesFn>(client_reload.trampoline)(game, manager, full);
    end_reload(1);
}

static void on_reload_resource_textures(void *game, void *manager, int skins, u32 unused, u64 skin_options, int full) {
    begin_reload();
    if (full) {
        resource_pack_title_invalidate(game);
    }
    reinterpret_cast<ReloadResourceTexturesFn>(texture_reload.trampoline)(game, manager, skins, unused, skin_options,
                                                                          full);
    if (!skins) {
        resource_pack_colormap_textures_changed();
    }
    end_reload(1);
}

int resource_lifecycle_install_hook() {
    state_resources_ready = 1;
    state_resource_epoch = 1;
    state_resource_reload.target = SEAM_MinecraftGame_loadClientResources;
    state_resource_reload.replacement = reinterpret_cast<u32>(on_load_client_resources);
    state_resource_reload.expected[0] = 0xE92D4FF0u;
    state_resource_reload.expected[1] = 0xE24DD03Cu;
    int result = s->host.install_hook(&state_resource_reload);
    if (result) {
        return -26;
    }
    result = hook_install_pair(&client_reload, SEAM_MinecraftGame_reloadClientResources, on_reload_client_resources,
                               0xE92D41F0u, 0xE1A05002u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&texture_reload, SEAM_MinecraftGame_reloadResourceTextures, on_reload_resource_textures,
                               0xE92D4FF0u, 0xE1A04000u);
    return result ? result : loading_timing_install();
}
