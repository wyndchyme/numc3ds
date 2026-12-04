#include "hud_text.h"
#include "../../hook_manager.h"
#include "../../seams.h"

static void set_hud_text_clip(void *scope, int x, int y, int width, int height, bool enabled) {
    constexpr int stock_vertical_inset = 2;
    // Centered item names and system notices share this clip, use the full label height for glyphs
    reinterpret_cast<void (*)(void *, int, int, int, int, bool)>(SEAM_RenderMaterial_pushScissorOverride)(
        scope, x, y - stock_vertical_inset, width, height + 2 * stock_vertical_inset, enabled);
}

int hud_text_install() {
    return hook_manager_patch_call(SEAM_HudText_setClipCall, 0xEB06F6FBu, reinterpret_cast<u32>(set_hud_text_clip));
}
