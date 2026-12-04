#include "global_resources_recovery.h"
#include "conversion/pack_json.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../world_transfer/world_transfer_fs.h"

static const char resource_lock[] = "sdmc:/Minecraft 3DS/resource_init_lock";
static const char menu_lock[] = "sdmc:/Minecraft 3DS/menu_load_lock";
constinit static NuMC3DS_Hook menu_ctor{}, menu_render{};
constinit static int enabled{}, resource_pending{}, menu_pending{};

static int write_lock(const char *path) {
    NativeJsonValue value;
    if (!wt_fs_mkdirs("sdmc:/Minecraft 3DS") || !pack_json_parse(reinterpret_cast<const u8 *>("{}"), 2, &value)) {
        return 0;
    }
    int result = pack_json_write(path, &value);
    pack_json_release(&value);
    return result;
}

int global_resources_recovery_pending() {
    return wt_fs_exists(resource_lock, nullptr) || wt_fs_exists(menu_lock, nullptr);
}
void global_resources_recovery_enable(int value) {
    enabled = value != 0;
}
int global_resources_recovery_begin() {
    if (resource_pending) {
        return 1;
    }
    if (!write_lock(resource_lock)) {
        return 0;
    }
    resource_pending = 1;
    return 1;
}
void global_resources_recovery_ready() {
    if (resource_pending) {
        wt_fs_delete_file(resource_lock);
        resource_pending = 0;
    }
}

void global_resources_recovery_reset() {
    wt_fs_delete_file(resource_lock);
    wt_fs_delete_file(menu_lock);
    resource_pending = menu_pending = 0;
}

static void *on_menu_ctor(void *self, void *game, void *client, u32 flags) {
    if (enabled) {
        menu_pending = write_lock(menu_lock);
    }
    return (reinterpret_cast<void *(*)(void *, void *, void *, u32)>(menu_ctor.trampoline))(self, game, client, flags);
}
static void on_menu_render(void *screen, void *a, void *b, u32 flags) {
    reinterpret_cast<void (*)(void *, void *, void *, u32)>(menu_render.trampoline)(screen, a, b, flags);
    if (menu_pending) {
        wt_fs_delete_file(menu_lock);
        menu_pending = 0;
    }
}
int global_resources_recovery_install() {
    int result = hook_install_pair(&menu_ctor, SEAM_MainMenuScreen_ctor, on_menu_ctor, 0xE92D4030u, 0xE1A04003u);
    return result ? result
                  : hook_install_layer_pair(&menu_render, SEAM_MainMenuScreen_render, on_menu_render, 0xE92D4010u,
                                            0xE3130080u);
}
