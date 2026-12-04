#include "../mob_effect_service.h"
#include "../../internal.h"

static int effect_present(const void *effect) {
    return (reinterpret_cast<int (*)(const void *, const void *)>(SEAM_MobEffectInstance_operatorNotEqual))(
        effect, reinterpret_cast<const void *>(SEAM_MobEffectInstance_empty));
}
static void effect_clear(void *effect) {
    cp(effect, reinterpret_cast<const void *>(SEAM_MobEffectInstance_empty), 0x10);
}
static void effect_removed(void *mob, void *effect) {
    void **vtable = mob ? *static_cast<void ***>(mob) : nullptr;
    if (vtable && vtable[SEAM_Mob_onEffectRemovedVtableOffset / sizeof(void *)]) {
        reinterpret_cast<void (*)(void *, void *)>(vtable[SEAM_Mob_onEffectRemovedVtableOffset / sizeof(void *)])(
            mob, effect);
    }
}

int mob_effect_remove(void *mob, int effect_id) {
    if (!mob || effect_id < 0) {
        return 0;
    }
    u8 *begin = *reinterpret_cast<u8 **>(static_cast<u8 *>(mob) + SEAM_Mob_effectVectorBegin);
    u8 *end = *reinterpret_cast<u8 **>(static_cast<u8 *>(mob) + SEAM_Mob_effectVectorEnd);
    if (!begin || !end || end < begin ||
        static_cast<unsigned>(effect_id) >= static_cast<unsigned>(end - begin) / 0x10) {
        return 0;
    }
    u8 *effect = begin + static_cast<unsigned>(effect_id) * 0x10;
    if (!effect_present(effect)) {
        return 0;
    }
    effect_removed(mob, effect);
    effect_clear(effect);
    return 1;
}

unsigned mob_effect_remove_all(void *mob) {
    unsigned removed = 0;
    if (!mob) {
        return 0;
    }
    u8 *effect = *reinterpret_cast<u8 **>(static_cast<u8 *>(mob) + SEAM_Mob_effectVectorBegin);
    u8 *end = *reinterpret_cast<u8 **>(static_cast<u8 *>(mob) + SEAM_Mob_effectVectorEnd);
    if (!effect || !end || end < effect || static_cast<unsigned>(end - effect) % 0x10) {
        return 0;
    }
    while (effect != end) {
        if (effect_present(effect)) {
            effect_removed(mob, effect);
            effect_clear(effect);
            removed++;
        }
        effect += 0x10;
    }
    return removed;
}
