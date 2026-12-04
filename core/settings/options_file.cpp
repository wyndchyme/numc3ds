#include "options_file.h"
#include "render_distance.h"
#include "video_settings.h"
#include "profiler_settings.h"
#include "old3ds_camera_settings.h"
#include "../game_views.h"
#include "../input/remapping_layout.h"
#include "../hook_manager.h"
#include "../state.h"

struct Property {
    const char *name, *value;
};
struct Properties {
    Property *begin, *end, *capacity;
};

constinit static NuMC3DS_Hook write_cleanup_hook{}, finish_save_hook{};

// the mounted writer returns success in r0, preserve it across the stock temporary destructors
[[gnu::naked]] static void return_write_result() {
    asm volatile(
        "mov r5, r0\n"
        "add r0, sp, #0x7c\n"
        "ldr ip, =%c[string_destroy]\n"
        "blx ip\n"
        "mov r0, sp\n"
        "ldr ip, =%c[stream_destroy]\n"
        "blx ip\n"
        "mov r0, r5\n"
        "add sp, sp, #0x84\n"
        "pop {r4-r8, r11, pc}\n"
        :
        : [string_destroy] "i"(SEAM_StrDtor), [stream_destroy] "i"(SEAM_FileManager_writeStreamDestroy));
}

[[gnu::naked]] static void finish_save() {
    asm volatile(
        "cmp r0, #0\n"
        "moveq r0, #1\n"
        "movne r0, #0\n"
        "strb r0, [r4, #%c[dirty]]\n"
        "add r0, sp, #0x1c\n"
        "ldr pc, =%c[resume]\n"
        :
        : [dirty] "i"(offsetof(OptionsView, dirty)), [resume] "i"(SEAM_Options_finishSaveResume));
}

static void read_properties(Properties *out, void *options) {
    reinterpret_cast<void (*)(void *, void *)>(SEAM_FileManager_readWrapped)(out, options);
    for (Property *entry = out->begin; entry && entry < out->end; entry++) {
        render_distance_read_preference(entry->name, entry->value);
        video_settings_read_preference(entry->name, entry->value);
        profiler_settings_read_preference(entry->name, entry->value);
        old3ds_camera_read_preference(entry->name, entry->value);
    }
}

static int write_properties(void *options, void *properties) {
    remapping_layout_append_properties(options, properties);
    render_distance_append_preferences(properties);
    video_settings_append_preferences(properties);
    profiler_settings_append_preferences(properties);
    old3ds_camera_append_preferences(properties);
    return (reinterpret_cast<int (*)(void *, void *)>(SEAM_FileManager_writeWrapped))(options, properties);
}

int options_file_install() {
    int result =
        hook_manager_patch_call(SEAM_Options_readPropertiesCall, 0xEBEEB51Bu, reinterpret_cast<u32>(read_properties));
    if (result) {
        return result;
    }
    result =
        hook_manager_patch_call(SEAM_Options_saveBindingsCall, 0xEBEEABDCu, reinterpret_cast<u32>(write_properties));
    if (result) {
        return result;
    }
    result = hook_install_pair(&write_cleanup_hook, SEAM_FileManager_writeWrappedCleanup, return_write_result,
                               0xE28D007Cu, 0xE320F000u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&finish_save_hook, SEAM_Options_finishSave, finish_save, 0xE28D001Cu, 0xE5C4A1C8u);
    if (result) {
        return result;
    }
    void *options = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions)(s->host.minecraft_game);
    if (options) {
        reinterpret_cast<ThisFn>(SEAM_Options_loadFromOptionMap)(options);
    }
    return 0;
}
