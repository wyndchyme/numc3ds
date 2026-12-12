#include "loading_music.h"
#include "music_streams.h"
#include "../../diagnostics/music_startup_trace.h"
#include "hook_manager.h"
#include "seams.h"
#include "rt.h"
#include "state.h"
#include "game_views.h"

enum {
    BACKEND_ACTIVE_SOUND_HASH = 0x84,
};

enum {
    MUSIC_MANAGER_ENGINE = 0x9D8,
    MUSIC_MANAGER_CONTEXT = 0x9DC,
    MUSIC_MANAGER_LAST_CONTEXT_ID = 0x9E0,
    MUSIC_CHANNEL = 0x5C,
    MUSIC_FADE_FLAG = 0x119,
    CROSSFADE_MILLISECONDS = 1500
};

/* MC3DS 1.9.19 MusicManager::tick (001DADD4) uses the context at +0x9DC and the timer at +0, SoundEngine embeds the
   FMOD backend at +8 with its channel at +0x5C. isPlaying compares native context and event pointer identities */

using MusicTickFn = void (*)(void *, void *);
using PlayMusicFn = void (*)(void *, void *);
using ChannelVolumeFn = int(__attribute__((pcs("aapcs-vfp"))) *)(void *, float);

constinit static NuMC3DS_Hook manager_hook{};
constinit static NuMC3DS_Hook play_hook{};
constinit static NuMC3DS_Hook fade_hook{};
constinit static NuMC3DS_Hook update_hook{};
constinit static NuMC3DS_Hook stop_hook{};
constinit static NuMC3DS_Hook situational_hook{};
constinit static int title_screen_reached{};
constinit static void *loading_screen{};
constinit static void *loading_game{};
constinit static void *menu_channel{};
constinit static void *game_channel{};
constinit static void *transition_backend{};
constinit static u32 fade_started{};
constinit static int transition_pending{};
constinit static int starting_music{};

static void *game_sound_engine(void *game) {
    return game ? *reinterpret_cast<void **>(static_cast<u8 *>(game) + SEAM_MinecraftGame_soundEngineOffset) : nullptr;
}

static void stop_crossfade() {
    if (menu_channel) {
        reinterpret_cast<int (*)(void *)>(SEAM_FMOD_Channel_Stop)(menu_channel);
    }
    if (game_channel && transition_backend &&
        *reinterpret_cast<void **>(static_cast<u8 *>(transition_backend) + MUSIC_CHANNEL) == game_channel) {
        reinterpret_cast<ChannelVolumeFn>(SEAM_FMOD_Channel_SetVolume)(game_channel, 1.0f);
    }
    menu_channel = nullptr;
    game_channel = nullptr;
    transition_backend = nullptr;
    music_streams_crossfade(nullptr, nullptr, 0);
}

static int title_screen_ready() {
    if (!title_screen_reached) {
        void *screen = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getScreen)(s->host.minecraft_game);
        title_screen_reached = screen && *static_cast<const u32 *>(screen) == SEAM_StartMenuScreen_vtable;
    }
    return title_screen_reached;
}

static void on_music_tick(void *manager, void *context) {
    if (context == reinterpret_cast<void *>(SEAM_MusicManager_menuContext) && !title_screen_ready()) {
        return;
    }
    void *engine = *reinterpret_cast<void **>(static_cast<u8 *>(manager) + MUSIC_MANAGER_ENGINE);
    if (loading_screen) {
        /* MinecraftGame's native selector returns this context when there is
           no player, a player can already exist before loading completes */
        context = reinterpret_cast<void *>(SEAM_MusicManager_menuContext);
    } else if (transition_pending && context != reinterpret_cast<void *>(SEAM_MusicManager_menuContext)) {
        /* skip the inter-track delay during a context change, keep the previous
           channel for the fade */
        *reinterpret_cast<void **>(static_cast<u8 *>(manager) + MUSIC_MANAGER_CONTEXT) = nullptr;
        *reinterpret_cast<int *>(static_cast<u8 *>(manager) + MUSIC_MANAGER_LAST_CONTEXT_ID) =
            *static_cast<int *>(context);
        *static_cast<int *>(manager) = 0;
    }
    if (engine && (loading_screen || transition_pending)) {
        *static_cast<u8 *>(static_cast<u8 *>(engine) + MUSIC_FADE_FLAG) = 0;
    }
    reinterpret_cast<MusicTickFn>(manager_hook.trampoline)(manager, context);
}

static void on_play_music(void *engine, void *event) {
    if (event == *reinterpret_cast<void **>(SEAM_MusicManager_menuContext + 4) && !title_screen_ready()) {
        return;
    }
    void *backend = static_cast<u8 *>(engine) + 8;
    void *previous = *reinterpret_cast<void **>(static_cast<u8 *>(backend) + MUSIC_CHANNEL);
    void *menu_event = *reinterpret_cast<void **>(SEAM_MusicManager_menuContext + 4);
    int handoff = transition_pending && !loading_screen && event != menu_event;
    if (handoff) {
        music_streams_crossfade(backend, previous,
                                *reinterpret_cast<u32 *>(static_cast<u8 *>(backend) + BACKEND_ACTIVE_SOUND_HASH));
        /* native playback stops the current channel first, so detach it until the replacement starts */
        *reinterpret_cast<void **>(static_cast<u8 *>(backend) + MUSIC_CHANNEL) = nullptr;
    }
    starting_music = 1;
    music_startup_trace("play-begin", "", 0);
    reinterpret_cast<PlayMusicFn>(play_hook.trampoline)(engine, event);
    music_startup_trace("play-end", "", 0);
    starting_music = 0;
    if (!handoff) {
        return;
    }
    void *next = *reinterpret_cast<void **>(static_cast<u8 *>(backend) + MUSIC_CHANNEL);
    if (!next) {
        *reinterpret_cast<void **>(static_cast<u8 *>(backend) + MUSIC_CHANNEL) = previous;
        music_streams_crossfade(nullptr, nullptr, 0);
        return;
    }
    transition_pending = 0;
    if (!previous || previous == next) {
        music_streams_crossfade(nullptr, nullptr, 0);
        return;
    }
    menu_channel = previous;
    game_channel = next;
    transition_backend = backend;
    fade_started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    reinterpret_cast<ChannelVolumeFn>(SEAM_FMOD_Channel_SetVolume)(next, 0.0f);
}

static void on_fade_music(void *engine) {
    if (!loading_screen && !transition_pending) {
        reinterpret_cast<void (*)(void *)>(fade_hook.trampoline)(engine);
    }
}

static void on_stop_music(void *backend) {
    if (!starting_music) {
        stop_crossfade();
        transition_pending = 0;
    }
    reinterpret_cast<void (*)(void *)>(stop_hook.trampoline)(backend);
}

static void on_sound_update(void *backend) {
    if (menu_channel && backend == transition_backend) {
        u32 elapsed = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - fade_started;
        if (*reinterpret_cast<void **>(static_cast<u8 *>(backend) + MUSIC_CHANNEL) != game_channel ||
            elapsed >= CROSSFADE_MILLISECONDS) {
            stop_crossfade();
        } else {
            float mix = static_cast<float>(elapsed) / static_cast<float>(CROSSFADE_MILLISECONDS);
            reinterpret_cast<ChannelVolumeFn>(SEAM_FMOD_Channel_SetVolume)(menu_channel, 1.0f - mix);
            reinterpret_cast<ChannelVolumeFn>(SEAM_FMOD_Channel_SetVolume)(game_channel, mix);
        }
    }
    reinterpret_cast<void (*)(void *)>(update_hook.trampoline)(backend);
    music_streams_update(backend);
}

/* during a dimension change the local player has no BlockSource and the native selector reads through null
   (kick mid-change); keep the current context until the player has a region again */
static void *on_situational_music(void *game) {
    void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game);
    if (player && !static_cast<EntityView *>(player)->region) {
        void *manager = *reinterpret_cast<void **>(static_cast<u8 *>(game) + SEAM_MinecraftGame_musicManagerOffset);
        void *current =
            manager ? *reinterpret_cast<void **>(static_cast<u8 *>(manager) + MUSIC_MANAGER_CONTEXT) : nullptr;
        return current ? current : reinterpret_cast<void *>(SEAM_MusicManager_menuContext);
    }
    return reinterpret_cast<void *(*)(void *)>(situational_hook.trampoline)(game);
}

void loading_music_begin(void *screen, void *game) {
    if (loading_screen == screen) {
        return;
    }
    stop_crossfade();
    loading_screen = screen;
    loading_game = game;
    transition_pending = 0;
    void *engine = game_sound_engine(game);
    if (engine) {
        *static_cast<u8 *>(static_cast<u8 *>(engine) + MUSIC_FADE_FLAG) = 0;
    }
}

void loading_music_finish(void *screen, int entered_world) {
    if (loading_screen != screen) {
        return;
    }
    loading_screen = nullptr;
    transition_pending = entered_world && game_sound_engine(loading_game);
    loading_game = nullptr;
}

int loading_music_install_hook() {
    int result = hook_install_pair(&manager_hook, SEAM_MusicManager_tick, on_music_tick, 0xE92D41F0u, 0xE1A05001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&play_hook, SEAM_SoundEngine_playMusic, on_play_music, 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&fade_hook, SEAM_SoundEngine_fadeToStopMusic, on_fade_music, 0xE5D01119u, 0xE3510000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&situational_hook, SEAM_MinecraftGame_getSituationalMusic, on_situational_music,
                               0xE92D47F0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&stop_hook, SEAM_SoundSystemFMOD_stopMusic, on_stop_music, 0xE92D4010u, 0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&update_hook, SEAM_SoundSystemFMOD_update, on_sound_update, 0xE92D40F8u, 0xE1A06000u);
}
