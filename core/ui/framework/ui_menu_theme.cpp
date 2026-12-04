#include "ui_menu_theme.h"
#include "hook_manager.h"
#include "rt.h"
#include "seams.h"

constinit static NuMC3DS_Hook menu_factory_hook{};

int ui_menu_theme_type(const char *resource, int type) {
    if (resource && (streq(resource, "textures/gui/spritesheet") || streq(resource, "textures/gui/spritesheet.png") ||
                     streq(resource, "textures/gui/controls") || streq(resource, "textures/gui/controls.png"))) {
        return 0;
    }
    return type;
}

static void *on_factory(void *factory, void *group, const void *location) {
    const char *resource = location ? *static_cast<const char *const *>(location) : nullptr;
    u32 themed[5] = {};
    if (ui_menu_theme_type(resource, 1) == 0) {
        (reinterpret_cast<ResourceLocationCtor>(SEAM_ResourceLocation_ctor))(themed, resource, 0);
        location = themed;
    }
    return (reinterpret_cast<void *(*)(void *, void *, const void *)>(menu_factory_hook.trampoline))(factory, group,
                                                                                                     location);
}

int ui_menu_theme_install() {
    return hook_install_pair(&menu_factory_hook, SEAM_NinePatchFactory_ctor, on_factory, 0xE92D4070u, 0xE1A04000u);
}
