#include "sign_text.h"
#include "../native_string.h"
#include "../hook_manager.h"

constinit static NuMC3DS_Hook glyph_scale_hook{};

[[gnu::naked]] static void sign_glyph_scale() {
    // use PE's 1/64 scale and shrink only glyphs taller than a sign row
    asm volatile(
        "vcmp.f32 s17, s22\n"
        "vmrs APSR_nzcv, fpscr\n"
        "vmovle.f32 s23, s31\n"
        "vdivgt.f32 s23, s22, s17\n"
        "vmul.f32 s16, s23, s19\n"
        "ldr pc, =%c0\n"
        :
        : "i"(SEAM_SignRenderer_glyphScaleResume));
}

static NativeGstdString *render_line(NativeGstdString *out, void *, const NativeGstdString *line, int) {
    native_string_construct(out, reinterpret_cast<const char *>(line->handle));
    return out;
}

int sign_text_install() {
    int result =
        hook_manager_patch_call(SEAM_SignRenderer_firstLineCopy, 0xEB14C305u, reinterpret_cast<u32>(render_line));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_SignRenderer_secondLineCopy, 0xEB14C2EFu, reinterpret_cast<u32>(render_line));
    return result ? result : hook_install_pair(&glyph_scale_hook, SEAM_SignRenderer_glyphScale, sign_glyph_scale,
                                                0xEECBBA00u, 0xEE2B8AA9u);
}
