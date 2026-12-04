#include "villager_professions.h"
#include "../hook_manager.h"
#include "../rt.h"

namespace {
constexpr int NitwitProfession = 5;

struct TextureEntry {
    u32 words[8];
};
struct TextureVector {
    TextureEntry *begin;
    TextureEntry *end;
    TextureEntry *capacity;
};
struct VillagerRendererView {
    u8 reserved[0x2A4];
    TextureVector professions;
};
struct ZombieVillagerRendererView {
    u8 reserved[0x2C0];
    TextureVector professions;
};
static_assert(sizeof(TextureEntry) == 0x20);
static_assert(sizeof(TextureVector) == 12);
static_assert(offsetof(VillagerRendererView, professions) == 0x2A4);
static_assert(offsetof(ZombieVillagerRendererView, professions) == 0x2C0);

void append_nitwit_texture(TextureVector &textures, void *group, const char *name) {
    const auto count = textures.end - textures.begin;
    auto *entries = static_cast<TextureEntry *>(reinterpret_cast<void *(*)(u32, int)>(SEAM_operator_new)(
        static_cast<u32>(count + 1) * sizeof(TextureEntry), 0));
    if (!entries) {
        return;
    }
    for (int i = 0; i < count; i++) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_TexturePtr_copyCtor)(&entries[i], &textures.begin[i]);
    }
    u32 location[5];
    reinterpret_cast<void (*)(void *, const char *, int)>(SEAM_ResourceLocation_ctor)(location, name, 0);
    reinterpret_cast<void (*)(void *, void *, const void *)>(SEAM_TexturePtr_ctorResource)(entries + count, group,
                                                                                           location);
    for (auto *entry = textures.begin; entry != textures.end; entry++) {
        reinterpret_cast<void (*)(void *)>(SEAM_TexturePtr_reset)(entry);
    }
    reinterpret_cast<void (*)(void *, int, int)>(SEAM_gstd_allocator_deallocate)(textures.begin,
                                                                                 textures.capacity - textures.begin, 0);
    textures = {entries, entries + count + 1, entries + count + 1};
}

void *on_villager_ctor(void *self, void *dispatcher, void *group, const void *geometry) {
    void *renderer = reinterpret_cast<void *(*)(void *, void *, void *, const void *)>(SEAM_VillagerRenderer_ctor)(
        self, dispatcher, group, geometry);
    append_nitwit_texture(static_cast<VillagerRendererView *>(renderer)->professions, group,
                          "textures/entity/villager/villager");
    return renderer;
}

void *on_zombie_ctor(void *self, void *dispatcher, void *group, const void *geometry, const void *inner,
                     const void *outer) {
    void *renderer = reinterpret_cast<void *(*)(void *, void *, void *, const void *, const void *, const void *)>(
        SEAM_ZombieVillagerRenderer_ctor)(self, dispatcher, group, geometry, inner, outer);
    append_nitwit_texture(static_cast<ZombieVillagerRendererView *>(renderer)->professions, group,
                          "textures/entity/zombie_villager/zombie_villager");
    return renderer;
}

[[gnu::used, gnu::noinline]] int display_profession(void *entity, const TextureVector *textures) asm(
    "numc3ds_villager_display_profession");
int display_profession(void *entity, const TextureVector *textures) {
    const int profession = reinterpret_cast<int (*)(void *)>(SEAM_Entity_getVariant)(entity);
    const auto count = textures->end - textures->begin;
    if (profession >= 0 && profession < count) {
        return profession;
    }
    // unknown professions use the unassigned robe, preserving the entity's network data
    return count > NitwitProfession ? NitwitProfession : 0;
}

[[gnu::naked]] void villager_profession() {
    __asm__ volatile("add r1, r6, #0x2a4\nb numc3ds_villager_display_profession\n");
}
[[gnu::naked]] void zombie_profession() {
    __asm__ volatile("add r1, r4, #0x2c0\nb numc3ds_villager_display_profession\n");
}
}  // namespace

int villager_professions_install() {
    int result = hook_manager_patch_call(SEAM_EntityRenderDispatcher_villagerCtorCall, 0xEBFC0E2Bu,
                                         reinterpret_cast<u32>(on_villager_ctor));
    if (!result) {
        result = hook_manager_patch_call(SEAM_EntityRenderDispatcher_zombieVillagerCtorCall, 0xEB003D86u,
                                         reinterpret_cast<u32>(on_zombie_ctor));
    }
    if (!result) {
        result = hook_manager_patch_call(SEAM_VillagerRenderer_professionCall, 0xEB0F6388u,
                                         reinterpret_cast<u32>(villager_profession));
    }
    if (!result) {
        result = hook_manager_patch_pointer(SEAM_VillagerRenderer_professionLimit, 0xE3500005u, 0xE3500006u);
    }
    if (!result) {
        result = hook_manager_patch_call(SEAM_ZombieVillagerRenderer_colorProfessionCall, 0xEB0B32D1u,
                                         reinterpret_cast<u32>(zombie_profession));
    }
    return result ? result
                  : hook_manager_patch_call(SEAM_ZombieVillagerRenderer_textureProfessionCall, 0xEB0B32A1u,
                                            reinterpret_cast<u32>(zombie_profession));
}
