#include "ui/framework/ui_resource_views.h"
#include "texture_load_guard.h"
#include "../hook_manager.h"
#include "../seams.h"
#include <cstddef>

using TextureLazyLoadFn = void (*)(void *location, void *container);

/* texture::prepare assumes lazy loading cannot fail and immediately asks an
 * empty ImageBuffer for its first pixel array, resource and SD failures do
 * occur, so preserve the invalid state and let the next preparation retry */
[[gnu::noinline, gnu::used]] static int load_texture_and_validate(void *location,
                                                                  void *container) asm("load_texture_and_validate");
[[gnu::noinline, gnu::used]] static int load_texture_and_validate(void *location, void *container) {
    reinterpret_cast<TextureLazyLoadFn>(SEAM_TextureLazyLoad)(location, container);
    if (!container) {
        return 0;
    }
    void *begin = *static_cast<void **>(container);
    void *end = *reinterpret_cast<void **>(static_cast<unsigned char *>(container) + 4);
    return begin && begin != end && static_cast<UiImageContainerView *>(container)->loaded != 0 &&
           *reinterpret_cast<u32 *>(static_cast<unsigned char *>(begin) + 8) != 0;
}

/* texture::prepare enters GPU upload after this lazy-load call, Unwind its four-register frame on load
   failure */
[[gnu::naked]] static void load_texture_or_abort_prepare() {
    __asm__ volatile(
        "push {r3, lr}\n"
        "bl load_texture_and_validate\n"
        "pop {r3, lr}\n"
        "cmp r0, #0\n"
        "bxne lr\n"
        "ldmia sp!, {r4, r5, r6, pc}\n");
}

namespace {

struct VertexShaderResourceView {
    u8 prefix[9];
    u8 loaded;
    void *binary;
    void *program;
};

static_assert(offsetof(VertexShaderResourceView, binary) == 0x0C);
static_assert(offsetof(VertexShaderResourceView, program) == 0x10);

unsigned create_shader_binary(const void *bytes, unsigned length, void **binary) {
    *binary = nullptr;
    return reinterpret_cast<unsigned (*)(const void *, unsigned, void **)>(SEAM_ShaderBinary_create)(
        length >= 12 ? bytes : nullptr, length, binary);
}

unsigned prepare_shader_program(void *binary, unsigned index, void **program) {
    constexpr unsigned success = 0x13000;
    auto *resource = reinterpret_cast<VertexShaderResourceView *>(
        reinterpret_cast<u8 *>(program) - offsetof(VertexShaderResourceView, program));
    *program = nullptr;
    const auto result = reinterpret_cast<unsigned (*)(void *, unsigned, void **)>(SEAM_ShaderProgram_prepare)(
        binary, index, program);
    resource->loaded = result == success;
    if (!resource->loaded && binary) {
        reinterpret_cast<void (*)(void *)>(SEAM_ShaderBinary_release)(binary);
        resource->binary = nullptr;
    }
    return result;
}

}  // namespace

int texture_load_guard_install() {
    int result = hook_manager_patch_call(SEAM_Texture_prepareLazyLoadCall, 0xEB12B1E6u,
                                         reinterpret_cast<u32>(load_texture_or_abort_prepare));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_VertexShaderResource_createBinaryCall, 0xEBFECBCAu,
                                     reinterpret_cast<u32>(create_shader_binary));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_VertexShaderResource_prepareProgramCall, 0xEBFECAD7u,
                                     reinterpret_cast<u32>(prepare_shader_program));
    return result ? result : hook_manager_patch_pointer(SEAM_VertexShaderResource_setLoaded, 0xE5C40009u, 0xE320F000u);
}
