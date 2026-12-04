#include <atomic>
#include "opt/particle/particle_view.h"

#include "game_views.h"
#include "video_render_settings.h"
#include "render_chunk_dirty.h"
#include "../hook_manager.h"
#include "../state.h"

enum {
    MATERIAL_SAMPLER = 12,
};

enum {
    TESSELLATION_AMBIENT_OCCLUSION = 0x4B,
};

/* SamplerStateDescription */
struct SamplerStateDescriptionView {
    u8 reserved00[0x8];
    u16 stage;
};

static_assert(offsetof(SamplerStateDescriptionView, stage) == 0x8, "SamplerStateDescriptionView.stage");

using Tessellate = int (*)(void *, void *, const int *, unsigned, unsigned);
using ReloadMaterials = void (*)(void *, const void *, void *);

constinit static NuMC3DS_Hook weather_hook{};
constinit static NuMC3DS_Hook tessellate_hook{}, materials_hook{}, weather_density_hook{}, splash_density_hook{},
    skies_hook{};
constinit static NuMC3DS_Hook client_update_hook{}, particle_acquire_hook{};
constinit static unsigned reduced_particles{};
constinit static std::atomic<u32> quality_materials_loaded{};
constinit static std::atomic<void *> pending_materials_game{};
constinit static unsigned quality_locations[2][5]{};
constinit static int quality_locations_ready{};

static void render_particle(void *particle, void *tessellator, float delta) {
    const float *current = static_cast<ParticleView *>(particle)->position;
    const float *previous = static_cast<ParticleView *>(particle)->previous_position;
    const float *camera = reinterpret_cast<const float *>(SEAM_Particle_renderCameraPosition);
    float x = previous[0] + (current[0] - previous[0]) * delta - camera[0];
    float y = previous[1] + (current[1] - previous[1]) * delta - camera[1];
    float z = previous[2] + (current[2] - previous[2]) * delta - camera[2];
    float maximum = static_cast<float>(video_settings_get(VIDEO_PARTICLE_DISTANCE));
    if (x * x + y * y + z * z <= maximum * maximum) {
        /* the native renderer keeps its separate near-camera exclusion */
        reinterpret_cast<void (*)(void *, void *, float)>((*static_cast<void ***>(particle))[0x10 / sizeof(void *)])(
            particle, tessellator, delta);
    }
}

enum { PARTICLE_TAKE_ANIMATION = 0x23 };

/* every particle comes from the engine's pool, and callers already accept null
   when a type reaches its cap, Reduced drops every second particle, so exactly
   half of the requested particles appear, Item pickup animation always stays */
static void *acquire_particle(void *engine, int type, const void *position, const void *velocity, u32 data) {
    int setting = video_settings_get(VIDEO_PARTICLES);
    if (type != PARTICLE_TAKE_ANIMATION &&
        (setting == VIDEO_OFF || (setting == VIDEO_FAST && (++reduced_particles & 1u)))) {
        return nullptr;
    }
    return (reinterpret_cast<void *(*)(void *, int, const void *, const void *, u32)>(
        particle_acquire_hook.trampoline))(engine, type, position, velocity, data);
}

static int tessellate(void *context, void *block, const int *position, unsigned data, unsigned flags) {
    u8 *ao = static_cast<u8 *>(context) + TESSELLATION_AMBIENT_OCCLUSION;
    u8 previous = *ao;
    if (!video_settings_get(VIDEO_SMOOTH_LIGHTING)) {
        *ao = 0;
    }
    int result = reinterpret_cast<Tessellate>(tessellate_hook.trampoline)(context, block, position, data, flags);
    *ao = previous;
    return result;
}

static int skies(void *) {
    return 1;
}

static void weather(void *renderer, float delta) {
    if (video_settings_get(VIDEO_WEATHER) != VIDEO_OFF) {
        reinterpret_cast<void (*)(void *, float)>(weather_hook.trampoline)(renderer, delta);
    }
}

/* this branch selects precipitation density without changing the saved Fancy flag */
[[gnu::used, gnu::noinline]] static int fancy_weather() asm("fancy_weather");
[[gnu::used, gnu::noinline]] static int fancy_weather() {
    return video_settings_get(VIDEO_WEATHER) != VIDEO_FAST;
}

/* entry uses the native weather frame, return fancy-weather state
   in r0, preserving r1-r3/r12/lr and d0-d7 across the helper with aligned SP */
[[gnu::naked]] static void weather_density() {
    __asm__ volatile(
        "push {r1-r3, r12, lr}\n"
        "sub sp, sp, #4\n"
        "vpush {d0-d7}\n"
        "bl fancy_weather\n"
        "vpop {d0-d7}\n"
        "add sp, sp, #4\n"
        "pop {r1-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_WeatherRenderer_densityResume));
}

/* entry uses the native splash frame, return fancy-weather state
   in r0 and compare it with zero, preserve r1-r3/r12/lr and d0-d7 with aligned SP */
[[gnu::naked]] static void splash_density() {
    __asm__ volatile(
        "push {r1-r3, r12, lr}\n"
        "sub sp, sp, #4\n"
        "vpush {d0-d7}\n"
        "bl fancy_weather\n"
        "vpop {d0-d7}\n"
        "add sp, sp, #4\n"
        "pop {r1-r3, r12, lr}\n"
        "cmp r0, #0\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_LevelRendererCamera_splashDensityResume));
}

/* weather sampling also produces the rain audio positions, keep it running when visual effects are disabled and
   suppress only its particle submission */
static void weather_particle(void *level, unsigned type, const void *position, const void *velocity, unsigned data) {
    if (video_settings_get(VIDEO_WEATHER) != VIDEO_OFF) {
        reinterpret_cast<void (*)(void *, unsigned, const void *, const void *, unsigned)>(SEAM_Level_addParticle)(
            level, type, position, velocity, data);
    }
}

static unsigned sampler(const unsigned *description, void **out) {
    unsigned limited[8];
    cp(limited, description, sizeof(limited));
    unsigned maximum = static_cast<unsigned>(video_settings_get(VIDEO_MIPMAP_LEVELS));
    if (limited[7] > maximum) {
        limited[7] = maximum;
    }
    if (limited[6] > limited[7]) {
        limited[6] = limited[7];
    }
    return (reinterpret_cast<unsigned (*)(const unsigned *, void **)>(SEAM_GdTextureStage_createSamplerState))(limited,
                                                                                                               out);
}

static int sampler_changed(const void *cached, const void *requested) {
    if (reinterpret_cast<int (*)(const void *, const void *)>(SEAM_SamplerState_descriptorsDiffer)(cached, requested)) {
        return 1;
    }
    unsigned stage = static_cast<const SamplerStateDescriptionView *>(requested)->stage;
    void *const *bindings = reinterpret_cast<void *const *>(SEAM_GdTextureStage_samplerBindings);
    void *sampler = *reinterpret_cast<void *const *>(static_cast<const u8 *>(requested) + MATERIAL_SAMPLER);
    if (!sampler) {
        sampler = bindings[3];
    }
    /* the eight-byte context cache omits the SDK sampler's LOD range */
    return stage < 3 && bindings[stage] != sampler;
}

static void reload_materials(void *group, const void *location, void *game) {
    if (!quality_locations_ready) {
        using LocationCtor = void (*)(void *, const char *, int);
        reinterpret_cast<LocationCtor>(SEAM_ResourceLocation_ctor)(quality_locations[0], "materials/sad3DS.json", 0);
        reinterpret_cast<LocationCtor>(SEAM_ResourceLocation_ctor)(quality_locations[1], "materials/fancy3DS.json", 0);
        quality_locations_ready = 1;
    }
    /* ResourceLocation identity is the interned name hash and source kind */
    const unsigned *key = static_cast<const unsigned int *>(location);
    int quality_list = static_cast<const u8 *>(location)[8] == 0 &&
                       ((key[0] == quality_locations[0][0] && key[1] == quality_locations[0][1]) ||
                        (key[0] == quality_locations[1][0] && key[1] == quality_locations[1][1]));
    if (!quality_list) {
        reinterpret_cast<ReloadMaterials>(materials_hook.trampoline)(group, location, game);
        return;
    }
    reinterpret_cast<ReloadMaterials>(materials_hook.trampoline)(
        group, quality_locations[video_settings_get(VIDEO_CLOUDS) == VIDEO_FANCY], game);
    std::atomic_store_explicit(&quality_materials_loaded, 1, std::memory_order_release);
}

void video_render_settings_changed(VideoSetting setting) {
    if (setting == VIDEO_CLOUDS || setting == VIDEO_MIPMAP_LEVELS) {
        if (setting == VIDEO_MIPMAP_LEVELS) {
            reinterpret_cast<void (*)(void *, int)>(SEAM_MinecraftGame_loadMaterialResources)(s->host.minecraft_game,
                                                                                              1);
        } else {
            reinterpret_cast<void (*)(void *, int)>(SEAM_MinecraftGame_reloadGraphicsMaterials)(
                s->host.minecraft_game, video_settings_get(VIDEO_CLOUDS) == VIDEO_FANCY);
        }
    } else if (setting == VIDEO_SMOOTH_LIGHTING) {
        void *renderer = static_cast<MinecraftGameView *>(s->host.minecraft_game)->level_renderer;
        render_chunk_dirty_all(renderer);
    }
}

void video_render_settings_resources_ready(void *game) {
    /* constructor materials exist before our hooks, refresh once after settings + resource stack are up (later reloads
       use the hooks). startup loads on the loader thread while main draws the splash w/ current materials, so wait for
       main's next client update */
    if (!std::atomic_load_explicit(&quality_materials_loaded, std::memory_order_acquire)) {
        std::atomic_store_explicit(&pending_materials_game, game, std::memory_order_release);
    }
}

/* ClientInstance::update(client, paused) passes paused to Minecraft::update,
   which skips every world tick while it is set */
static void client_update(void *client, int paused) {
    void *game = std::atomic_exchange_explicit(&pending_materials_game, nullptr, std::memory_order_acquire);
    if (game) {
        if (!std::atomic_load_explicit(&quality_materials_loaded, std::memory_order_acquire)) {
            reinterpret_cast<void (*)(void *, int)>(SEAM_MinecraftGame_loadMaterialResources)(game, 1);
        }
    }
    reinterpret_cast<void (*)(void *, int)>(client_update_hook.trampoline)(client, paused);
}

int video_render_settings_install() {
    video_settings_apply_console_defaults();
    int result = hook_install_layer_pair(&particle_acquire_hook, SEAM_ParticleEngine_acquireParticle, acquire_particle,
                                         0xe92d4fffu, 0xe24dd054u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_ParticleEngine_renderParticleCall, 0xe12fff32u,
                                     reinterpret_cast<u32>(render_particle));
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&tessellate_hook, SEAM_BlockTessellator_tessellateInWorld, tessellate, 0xe92d4ff0u,
                                     0xe24dd06cu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&weather_hook, SEAM_WeatherRenderer_render, weather, 0xe92d4ff0u, 0xe1a04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&skies_hook, SEAM_Options_getFancySkies, skies, 0xe2800c01u, 0xe1d005d4u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&weather_density_hook, SEAM_WeatherRenderer_densityHook, weather_density, 0xe594000cu,
                               0xe1d006deu);
    if (result) {
        return result;
    }
    result = hook_install_pair(&splash_density_hook, SEAM_LevelRendererCamera_splashDensityHook, splash_density,
                               0xe1d006deu, 0xe3500000u);
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_LevelRendererCamera_weatherParticleCall, 0xeb07f18fu,
                                     reinterpret_cast<u32>(weather_particle));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_MaterialSampler_createCall, 0xebfee01bu, reinterpret_cast<u32>(sampler));
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_SamplerState3DS_compareCall, 0xeb0005fau, reinterpret_cast<u32>(sampler_changed));
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&materials_hook, SEAM_RenderMaterialGroup_reload, reload_materials, 0xe92d40f0u, 0xe1a04000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&client_update_hook, SEAM_ClientInstance_update, client_update, 0xe92d4010u,
                                   0xe1a04000u);
}
