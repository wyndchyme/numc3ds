#include "ui/framework/ui_resource_views.h"
#include "ui_widgets.h"
#include "ui_seam_bridge.h"
#include "render/map/map_transform.h"

void ui_cached_text_draw_scaled(void *screen, UiCachedText *cache, float x, float y, float shadow_offset, float scale,
                                const Color *color) {
    void *font = ui_screen_font(screen);

    if (!font || !cache || !cache->ready || !cache->text[0] || !color || color->a <= 0.0f || scale <= 0.0f) {
        return;
    }

    /* Font_drawWithShadow (0055BB84) leaves RGBA and formatting flags from its final text pass, restore both
       after scaled overlay drawing */
    u32 saved_color[4];
    u8 saved_format[4];
    cp(saved_color, reinterpret_cast<u8 *>(&(static_cast<UiFontView *>(font))->color), sizeof(saved_color));
    cp(saved_format, static_cast<u8 *>((static_cast<UiFontView *>(font))->format), sizeof(saved_format));

    MapTransform transform;
    map_transform_push(&transform);
    map_transform_translate(&transform, x, y, 0.0f);
    map_transform_scale(&transform, scale);

    /* use the native font material and shadow/state handling, Font_draw
       resets shader tint, so fading belongs in the glyph color argument */
    (reinterpret_cast<DrawText>(SEAM_DrawText))(font, 0.0f, 0.0f, shadow_offset, &cache->handle, color,
                                                shadow_offset > 0.0f ? 1 : 0, 0u);

    cp(reinterpret_cast<u8 *>(&(static_cast<UiFontView *>(font))->color), saved_color, sizeof(saved_color));
    cp(static_cast<u8 *>((static_cast<UiFontView *>(font))->format), saved_format, sizeof(saved_format));

    (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
        reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<const void *>(SEAM_UiWhiteColor));
    map_transform_pop(&transform);
}
