#include "texture_memory_trace.h"
#include "network_debug.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"

enum {
    TEXTURE_DESCRIPTION_FORMAT = 0xC,
};

enum {
    TEXTURE_NAME = 0x84,
    TEXTURE_DESCRIPTION = 0x50,
    TEXTURE_DESCRIPTION_MIP_COUNT = 0x20,
    TEXTURE_PIXEL_ALLOCATION = 0x38,
    TEXTURE_OWNED_PIXELS = 0x3C,
};

constinit static NuMC3DS_Hook upload_hook{}, release_hook{};

/* texture::prepare uploads the description at +0x50, the resource location's first word is its interned path */
static const char *texture_name(const u8 *texture) {
    const char *name = *reinterpret_cast<const char *const *>(texture + TEXTURE_NAME);
    return name ? name : "(unnamed)";
}

static void log_texture(const char *message, const u8 *texture, const u8 *description) {
    if (!net_log_open(NET_LOG_INFO, "texture", message)) {
        return;
    }
    net_log_text("name", description == texture + TEXTURE_DESCRIPTION ? texture_name(texture) : "(external)");
    net_log_dec("width", *reinterpret_cast<const u32 *>(description + 4));
    net_log_dec("height", *reinterpret_cast<const u32 *>(description + 8));
    net_log_dec("format", description[TEXTURE_DESCRIPTION_FORMAT]);
    net_log_dec("mips", *reinterpret_cast<const u32 *>(description + TEXTURE_DESCRIPTION_MIP_COUNT));
    net_log_dec("bytes", reinterpret_cast<u32 (*)(const void *)>((*reinterpret_cast<u32 *const *>(description))[0])(
                             description));
    net_log_close();
}

static void on_upload(void *texture, void *context, void *description, void *pixels) {
    reinterpret_cast<void (*)(void *, void *, void *, void *)>(upload_hook.trampoline)(texture, context, description,
                                                                                       pixels);
    if (net_log_enabled(NET_LOG_INFO)) {
        log_texture("upload", static_cast<const u8 *>(texture), static_cast<const u8 *>(description));
    }
}

static void on_release(void *texture) {
    const u8 *bytes = static_cast<const u8 *>(texture);
    if (net_log_enabled(NET_LOG_INFO) && (*reinterpret_cast<const u32 *>(bytes + TEXTURE_PIXEL_ALLOCATION) ||
                                          *reinterpret_cast<const u32 *>(bytes + TEXTURE_OWNED_PIXELS))) {
        log_texture("release", bytes, bytes + TEXTURE_DESCRIPTION);
    }
    reinterpret_cast<void (*)(void *)>(release_hook.trampoline)(texture);
}

int texture_memory_trace_install() {
    (void)hook_install_layer_pair(&upload_hook, SEAM_Texture3DS_createFromContainer, on_upload, 0xE1A00000u,
                                  0xE92D47F0u);
    (void)hook_install_layer_pair(&release_hook, SEAM_Texture3DS_releaseGpuResources, on_release, 0xE1A00000u,
                                  0xE92D4070u);
    return 0;
}
