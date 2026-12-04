#include "skin_selection_persistence.h"
#include "skin_native_views.h"
#include "../hook_manager.h"
#include "../seams.h"

constinit static NuMC3DS_Hook defer_save_hook{};
constinit static SkinRepositoryView *pending_repository{};

[[gnu::noinline, gnu::used]] static void defer_save(SkinRepositoryView *repository) asm(
    "numc3ds_defer_skin_selection_save");

static void defer_save(SkinRepositoryView *repository) {
    pending_repository = repository;
}

// the retail constructor reaches this save before SD skin packs are registered
[[gnu::naked]] static void defer_constructor_save() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r6\n"
        "bl numc3ds_defer_skin_selection_save\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_SkinRepository_initialSelectionSaveResume));
}

int skin_selection_persistence_install() {
    return hook_install_pair(&defer_save_hook, SEAM_SkinRepository_initialSelectionSave, defer_constructor_save,
                             0xE5960050u, 0xE280000Cu);
}

void skin_selection_persistence_finish(SkinRepositoryView *repository) {
    if (repository != pending_repository) {
        return;
    }
    pending_repository = nullptr;
    const auto *skin = static_cast<const SkinNativeView *>(repository->current_skin);
    if (!skin) {
        return;
    }
    void *options = repository->saved_name_source;
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_Options_assignSkinName)(options, &skin->name);
    reinterpret_cast<void (*)(void *)>(SEAM_Options_markDirty)(options);
    reinterpret_cast<void (*)(void *)>(SEAM_Options_saveToOptionFile)(options);
}
