#include "xp_progress_bar.h"
#include "ui_widgets.h"
#include "ui_runtime.h"
#include "../../render/texture_views.h"

enum {
    BAR_SOURCE_WIDTH = 182,
    BAR_SOURCE_HEIGHT = 5,
    BAR_SCALE = 2,
    BAR_X = (400 - BAR_SOURCE_WIDTH * BAR_SCALE) / 2,
    BAR_Y = 204,
    BAR_EMPTY_Y = 64,
    BAR_FULL_Y = 69
};

static void build_mesh(UiMeshCache *cache, UiXpProgressBar *bar, int source_y, int source_width) {
    void *tess = reinterpret_cast<void *>(SEAM_UiTessellator);
    TessellatorVertexUvFn vertex = reinterpret_cast<TessellatorVertexUvFn>(SEAM_Tessellator_vertexUVFloats);
    float left = static_cast<float>(BAR_X), right = static_cast<float>(BAR_X + source_width * BAR_SCALE),
          top = static_cast<float>(BAR_Y), bottom = static_cast<float>(BAR_Y + BAR_SOURCE_HEIGHT * BAR_SCALE);
    float u2 = static_cast<float>(source_width) / static_cast<float>(bar->texture_width),
          v1 = static_cast<float>(source_y) / static_cast<float>(bar->texture_height),
          v2 = static_cast<float>(source_y + BAR_SOURCE_HEIGHT) / static_cast<float>(bar->texture_height);
    (reinterpret_cast<TessellatorBeginFn>(SEAM_Tessellator_beginMaxVertices))(tess, 4u);
    vertex(tess, left, bottom, 0.0f, 0.0f, v2);
    vertex(tess, right, bottom, 0.0f, u2, v2);
    vertex(tess, right, top, 0.0f, u2, v1);
    vertex(tess, left, top, 0.0f, 0.0f, v1);
    (reinterpret_cast<TessellatorEndFn>(SEAM_Tessellator_end))(cache->words, tess, nullptr, 0);
    cache->texture = bar->texture;
    cache->ready = 1;
}

void xp_progress_bar_reset(UiXpProgressBar *bar) {
    if (!bar) {
        return;
    }
    ui_mesh_cache_reset(&bar->empty);
    ui_mesh_cache_reset(&bar->fill);
    zero(bar, sizeof(*bar));
    bar->source_fill = -1;
}

int xp_progress_bar_build(void *screen, UiXpProgressBar *bar) {
    if (!screen || !bar) {
        return 0;
    }
    xp_progress_bar_reset(bar);
    void *client = ui_screen_client(screen);
    void *gui = client ? (reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getGui))(client) : nullptr;
    if (!gui) {
        return 0;
    }
    bar->material = static_cast<u8 *>(gui) + SEAM_GuiData_uiTexturedMaterialOffset;
    bar->texture = static_cast<u8 *>(gui) + SEAM_GuiData_iconsTextureOffset;
    void *texture;
    texture = (reinterpret_cast<TexturePtrDerefFn>(SEAM_TexturePtr_deref))(bar->texture);
    if (!texture) {
        return 0;
    }
    bar->texture_width = static_cast<int>((static_cast<const TextureDescriptionView *>(texture))->width);
    bar->texture_height = static_cast<int>((static_cast<const TextureDescriptionView *>(texture))->height);
    if (bar->texture_width < BAR_SOURCE_WIDTH || bar->texture_height < BAR_FULL_Y + BAR_SOURCE_HEIGHT) {
        return 0;
    }
    build_mesh(&bar->empty, bar, BAR_EMPTY_Y, BAR_SOURCE_WIDTH);
    bar->ready = bar->empty.ready;
    return bar->ready;
}

void xp_progress_bar_draw(void *, UiXpProgressBar *bar, float percent, int, int) {
    if (!bar || !bar->ready || !bar->material || !bar->texture) {
        return;
    }
    if (percent < 0.0f) {
        percent = 0.0f;
    }
    if (percent > 100.0f) {
        percent = 100.0f;
    }
    int source_width = static_cast<int>(percent * static_cast<float>(BAR_SOURCE_WIDTH) / 100.0f);
    if (source_width != bar->source_fill) {
        ui_mesh_cache_reset(&bar->fill);
        bar->source_fill = source_width;
        if (source_width > 0) {
            build_mesh(&bar->fill, bar, BAR_FULL_Y, source_width);
        }
    }
    (reinterpret_cast<GuiShaderColorFn>(SEAM_GuiComponent_setShaderColor))(
        reinterpret_cast<void *>(SEAM_UiShaderColorGlobal), reinterpret_cast<const void *>(SEAM_UiWhiteColor));
    (reinterpret_cast<MeshRenderTexturedFn>(SEAM_Mesh_renderTextured))(bar->empty.words, bar->material, bar->texture, 0,
                                                                       0);
    if (bar->fill.ready) {
        (reinterpret_cast<MeshRenderTexturedFn>(SEAM_Mesh_renderTextured))(bar->fill.words, bar->material, bar->texture,
                                                                           0, 0);
    }
}
