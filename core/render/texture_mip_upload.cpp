#include "texture_mip_upload.h"

#include "../hook_manager.h"
#include "../state.h"
#include "texture_views.h"

enum {
    TEXTURE_OWNED_PIXELS = 0x3C,
    TEXTURE_PIXEL_ALLOCATION = 0x38,
    TEXTURE_HAS_OWNED_PIXELS = 0x34,
};

enum { NATIVE_MIP_STAGING_BYTES = 0x2A0000 };

struct TextureResourceDescription {
    u32 width, height, mip_count, format, layout, location;
};

constinit static NuMC3DS_Hook upload_hook{};

static void upload(void *texture, void *context, void *description, void *pixels) {
    const TextureDescriptionView *view = static_cast<const TextureDescriptionView *>(description);
    u32 mip_count = view->mip_count;
    u32 bytes = 0;
    if (mip_count > 1) {
        bytes = view->vtable[TEXTURE_DESCRIPTION_VTBL_BYTE_SIZE](description);
    }
    if (bytes <= NATIVE_MIP_STAGING_BYTES) {
        reinterpret_cast<void (*)(void *, void *, void *, void *)>(upload_hook.trampoline)(texture, context,
                                                                                           description, pixels);
        return;
    }

    /* the native mip path DMA-copies into a fixed VRAM staging allocation, larger chains use an SDK FCRAM resource
       with the same pixel data, format, and mip levels. copyInitialData doesn't take over the source */
    reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_Texture3DS_copyDescription)(texture, context, description);
    TextureResourceDescription resource = {
        view->width, view->height,
        mip_count,   reinterpret_cast<u32 (*)(u8)>(SEAM_Texture3DS_toNativeFormat)(view->format),
        8,           1};
    void **owned = reinterpret_cast<void **>(static_cast<u8 *>(texture) + TEXTURE_OWNED_PIXELS);
    u32 result = reinterpret_cast<u32 (*)(void *, void *, int, void *, int)>(SEAM_GdResource_createTexture2D)(
        &resource, pixels, 0, owned, 1);
    if (!(result & 0x80000000u) && *owned) {
        u32 levels[2] = {0, mip_count - 1};
        result = reinterpret_cast<u32 (*)(void *, void *, void *)>(SEAM_GdTextureStage_createTexture2D)(
            *owned, levels, static_cast<u8 *>(texture) + TEXTURE_PIXEL_ALLOCATION);
        if (!(result & 0x80000000u)) {
            *(static_cast<u8 *>(texture) + TEXTURE_HAS_OWNED_PIXELS) = 1;
        }
    }
    /* texture::prepare clears the mip image's pointer after this call, leave the source allocation to the native
       deferred-free queue */
    reinterpret_cast<void (*)(void *, void *)>(SEAM_RenderContext_deferTextureDataFree)(
        *reinterpret_cast<void **>(SEAM_RenderContext_instance), pixels);
}

int texture_mip_upload_install() {
    return hook_install_pair(&upload_hook, SEAM_Texture3DS_createFromContainer, upload, 0xE1A00000u, 0xE92D47F0u);
}
