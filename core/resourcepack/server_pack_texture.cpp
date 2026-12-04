#include "../../diagnostics/resourcepack/service_trace.h"
#include "server_pack_texture.h"
#include "server_pack_resources.h"
#include "../state.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../../diagnostics/network_debug.h"

constinit static NuMC3DS_Hook location_ctor_hook{};
constinit static NuMC3DS_Hook texture_load_hook{};

static void on_atlas_location(void *location, const char *resource, int type) {
    char filename[WT_FS_MAX_PATH];
    if (server_pack_resources_texture_path(resource, filename, sizeof(filename))) {
        /* texture::setSource compares the location hash before releasing its GPU image, hash the physical
           stack image for replacement tracking */
        resource = filename;
        type = 6;
    }
    reinterpret_cast<void (*)(void *, const char *, int)>(location_ctor_hook.trampoline)(location, resource, type);
}

static void on_atlas_texture_load(void *location, void *container) {
    char filename[WT_FS_MAX_PATH];
    const char *resource = location ? *static_cast<const char **>(location) : nullptr;
    if (container && server_pack_resources_texture_path(resource, filename, sizeof(filename))) {
        void *platform = reinterpret_cast<void *(*)()>(SEAM_AppPlatform_singleton)();
        u32 path = 0;
        u32 scratch = 0;
        int result = 0;
        if (platform) {
            reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&path, filename, &scratch);
            result =
                reinterpret_cast<int (*)(void *, void *, void *)>(SEAM_Texture3DS_load3DST)(platform, &path, container);
            reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&path);
        }
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_pack_texture_atlas_texture_load(filename, result != 0));
        return;
    }
    reinterpret_cast<void (*)(void *, void *)>(texture_load_hook.trampoline)(location, container);
}

int server_pack_texture_install_hooks() {
    location_ctor_hook.target = SEAM_ResourceLocation_ctor;
    location_ctor_hook.replacement = reinterpret_cast<u32>(on_atlas_location);
    location_ctor_hook.expected[0] = 0xE92D4070u;
    location_ctor_hook.expected[1] = 0xE3A03000u;
    int result = s->host.install_hook(&location_ctor_hook);
    if (result) {
        return result;
    }
    texture_load_hook.target = SEAM_TextureLazyLoad;
    texture_load_hook.replacement = reinterpret_cast<u32>(on_atlas_texture_load);
    texture_load_hook.expected[0] = 0xE92D4070u;
    texture_load_hook.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&texture_load_hook);
}
