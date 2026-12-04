#include "ui/framework/ui_types.h"
#include "ui/framework/ui_resource_views.h"
#include "ui/framework/ui_runtime.h"
#include "game_views.h"
#include "../core/render/texture_views.h"
#include "item/map_saved_data_view.h"
#include "minimap_trace.h"
#include "network_debug.h"
#include "../core/runtime/thread_identity.h"
#include "../core/seams.h"

constinit static u32 reported{};
constinit static unsigned samples{}, chunks{}, available{};
constinit static void *sample_data{};

void minimap_trace_reset() {
    sample_data = nullptr;
    samples = chunks = available = 0;
}

void minimap_trace_chunk(void *chunk) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    chunks++;
    available += chunk != nullptr;
}

void minimap_trace_sample(void *data) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    samples++;
    sample_data = data;
}

void minimap_trace_scope(void *screen, void *level, int active, void *owner_thread) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    if (now - reported < 2000) {
        return;
    }
    reported = now;
    if (net_log_open(NET_LOG_INFO, "minimap", "state")) {
        net_log_dec("active", active);
        net_log_hex("level", reinterpret_cast<u32>(level));
        net_log_hex("thread", reinterpret_cast<u32>(runtime_thread_identity()));
        net_log_hex("owner", reinterpret_cast<u32>(owner_thread));
        void *game = ui_screen_game(screen);
        void *player = reinterpret_cast<void *(*)(void *)>(SEAM_Player_getPlayer)(game);
        if (player) {
            net_log_signed("dimension", reinterpret_cast<int (*)(void *)>((*static_cast<void ***>(player))[126])(player));
        }
        auto *nether = static_cast<UiSpriteView *>(static_cast<UiInGamePlayScreenView *>(screen)->nether_map_sprite);
        net_log_hex("nether_sprite", reinterpret_cast<u32>(nether));
        if (nether) {
            // Inspect the existing reference without loading a texture during diagnostics
            const auto *texture = reinterpret_cast<const u8 *const *>(nether->texture)[1];
            net_log_hex("nether_texture", reinterpret_cast<u32>(texture));
            if (texture) {
                const auto *description = reinterpret_cast<const TextureDescriptionView *>(texture + 0x50);
                net_log_text("nether_resource", *reinterpret_cast<const char *const *>(texture + 0x84));
                net_log_dec("nether_ready", texture[0x34]);
                net_log_dec("nether_width", description->width);
                net_log_dec("nether_height", description->height);
                net_log_hex("nether_gpu", *reinterpret_cast<const u32 *>(texture + 0x38));
            }
        }
        net_log_dec("samples", samples);
        net_log_dec("chunks", chunks);
        net_log_dec("available", available);
        int sector = static_cast<UiInGamePlayScreenView *>(screen)->map_sector;
        net_log_signed("sector", sector);
        if (static_cast<unsigned>(sector) < 32) {
            net_log_hex(
                "sprite",
                *reinterpret_cast<u32 *>(
                    reinterpret_cast<u8 *>((static_cast<UiInGamePlayScreenView *>(screen))->map_sprites) + sector * 4));
        }
        if (active && sample_data) {
            u32 *pixels = static_cast<MapSavedDataView *>(sample_data)->pixels;
            unsigned colored = 0;
            for (unsigned i = 0; i < 128 * 128; i++) {
                colored += pixels[i] != 0;
            }
            net_log_dec("colored", colored);
            net_log_dec("dirty", static_cast<MapSavedDataView *>(sample_data)->dirty);
        }
        net_log_close();
    }
    samples = chunks = available = 0;
    sample_data = nullptr;
}
