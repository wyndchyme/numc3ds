#include "skin_texture_loader.h"
#include "skin_types.h"
#include "../util/string_util.h"
#include "../../state.h"
#include "../../seams.h"

using ResourceLoaderLoadTextureFn = u32 (*)(void *loader, void *location, void *texture_data);
using AppPlatformSingletonFn = void *(*)();
using Texture3DSLoadFn = u32 (*)(void *platform, const void *path, void *texture_data);
using StrCtorFn = void (*)(void *out, const char *text, void *scratch);
using StrDtorFn = void (*)(void *out);

constinit static NuMC3DS_Hook s_load_texture_hook{};

static int path_has_prefix(const char *path, const char *prefix) {
    if (!path || !prefix) {
        return 0;
    }
    unsigned int i;
    for (i = 0; prefix[i]; i++) {
        if (path[i] != prefix[i]) {
            return 0;
        }
    }
    return path[i] == '/' || path[i] == '\0';
}

static u32 on_resource_loader_load_texture(void *loader, void *location, void *texture_data) {
    const char *path = location ? *static_cast<const char **>(location) : nullptr;
    if (path_has_prefix(path, NUMC3DS_SKINS_DIR) || path_has_prefix(path, NUMC3DS_SKIN_PACKS_DIR)) {
        void *platform = reinterpret_cast<AppPlatformSingletonFn>(SEAM_AppPlatform_singleton)();
        if (platform) {
            u32 path_obj = 0;
            u32 scratch = 0;
            reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&path_obj, path, &scratch);
            u32 result =
                reinterpret_cast<Texture3DSLoadFn>(SEAM_Texture3DS_load3DST)(platform, &path_obj, texture_data);
            reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&path_obj);
            return result;
        }
        return 0;
    }
    return (reinterpret_cast<ResourceLoaderLoadTextureFn>(s_load_texture_hook.trampoline))(loader, location,
                                                                                           texture_data);
}

int skin_texture_loader_install_hook() {
    s_load_texture_hook.target = SEAM_ResourceLoader_loadTexture;
    s_load_texture_hook.replacement = reinterpret_cast<u32>(on_resource_loader_load_texture);
    s_load_texture_hook.expected[0] = 0xE92D43F0u;
    s_load_texture_hook.expected[1] = 0xE24DD014u;
    return s->host.install_hook(&s_load_texture_hook);
}
