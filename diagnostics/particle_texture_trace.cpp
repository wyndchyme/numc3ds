#include "particle_texture_trace.h"
#include "network_debug.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"

namespace {
struct Sample {
    const void *texture_entry;
    const void *texture;
};
constinit Sample samples[3]{};
constinit unsigned reports{};
}

[[gnu::used, gnu::noinline]] static const void *texture_key(const void *entry, const void *particle)
    asm("particle_texture_trace_key");
[[gnu::used, gnu::noinline]] static const void *texture_key(const void *entry, const void *particle) {
    const void *texture = reinterpret_cast<const void *(*)(const void *)>(SEAM_CachedTextureGroupEntry_get)(entry);
    if (!sd_logger_enabled()) {
        return texture;
    }
    unsigned type = *reinterpret_cast<const u32 *>(static_cast<const u8 *>(particle) + 0x60);
    unsigned index;
    switch (type) {
        case 4: index = 0; break;
        case 9: index = 1; break;
        case 16: index = 2; break;
        default: return texture;
    }
    Sample &previous = samples[index];
    if ((previous.texture_entry != entry || previous.texture != texture) && reports < 24) {
        if (net_log_open(NET_LOG_INFO, "particle_texture", "burning_effect")) {
            net_log_dec("type", type);
            net_log_hex("particle", reinterpret_cast<u32>(particle));
            net_log_hex("entry", reinterpret_cast<u32>(entry));
            net_log_hex("texture", reinterpret_cast<u32>(texture));
            net_log_flag("smoke_flame_share_texture", type == 16
                ? (samples[0].texture_entry && texture == samples[0].texture) ||
                  (samples[1].texture_entry && texture == samples[1].texture)
                : samples[2].texture_entry && texture == samples[2].texture);
            net_log_close();
            previous = {entry, texture};
            reports++;
        }
    }
    return texture;
}

[[gnu::naked]] static void texture_key_call() {
    // the acquisition loop retains the particle in r4 at this call
    __asm__ volatile("mov r1, r4\nb particle_texture_trace_key\n");
}

int particle_texture_trace_install() {
    return hook_manager_patch_call(SEAM_ParticleEngine_textureKeyCall, 0xeb124c8eu,
                                   reinterpret_cast<u32>(texture_key_call));
}
