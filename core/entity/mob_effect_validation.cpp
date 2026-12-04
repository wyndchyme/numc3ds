#include "mob_effect_validation.h"
#include "../hook_manager.h"
#include "../seams.h"

enum { EFFECT_ID_LIMIT = 25, EFFECT_ICON_OFFSET = 0x20 };

constinit static NuMC3DS_Hook add_hook{}, packet_hook{}, icon_hook{};

static const void *effect_by_id(int id) {
    if (static_cast<unsigned>(id) >= EFFECT_ID_LIMIT) {
        return nullptr;
    }
    return (reinterpret_cast<const void *const *>(SEAM_MobEffect_registry))[id];
}

static void add_effect(void *mob, const int *effect) {
    if (effect_by_id(*effect)) {
        reinterpret_cast<void (*)(void *, const void *)>(add_hook.trampoline)(mob, effect);
    }
}

struct EffectPacketView {
    u8 reserved[0x18];
    int effect_id;
};
static_assert(offsetof(EffectPacketView, effect_id) == 0x18, "MobEffectPacket effect ID");

static void receive_effect(void *handler, void *sender, const EffectPacketView *packet) {
    if (effect_by_id(packet->effect_id)) {
        reinterpret_cast<void (*)(void *, void *, const void *)>(packet_hook.trampoline)(handler, sender, packet);
    }
}

[[gnu::used]] static int effect_icon(const int *instance) asm("effect_icon");
[[gnu::used]] static int effect_icon(const int *instance) {
    const u8 *effect = static_cast<const u8 *>(effect_by_id(*instance));
    return effect ? *reinterpret_cast<const int *>(effect + EFFECT_ICON_OFFSET) : -1;
}

/* r4 points to the effect instance, the continuation compares r0 with zero */
[[gnu::naked]] static void lookup_icon() {
    __asm__ volatile(
        "push {r1-r3, r12, lr}\n"
        "sub sp, sp, #4\n"
        "mov r0, r4\n"
        "bl effect_icon\n"
        "add sp, sp, #4\n"
        "pop {r1-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_Hud_effectIconResume));
}

int mob_effect_validation_install() {
    int result = hook_install_pair(&add_hook, SEAM_Mob_addEffect, add_effect, 0xE92D4FF0u, 0xE24DD024u);
    if (!result) {
        result = hook_install_pair(&packet_hook, SEAM_ClientNetworkHandler_handleMobEffectPacket, receive_effect,
                                   0xE92D4070u, 0xE24DD018u);
    }
    return result ? result
                  : hook_install_pair(&icon_hook, SEAM_Hud_effectIconLookup, lookup_icon, 0xE1A00004u, 0xE5900000u);
}
