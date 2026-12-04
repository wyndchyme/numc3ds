#include "ui/framework/ui_resource_views.h"
#include "../../seams.h"
#include "ui_native_clip.h"

#include "internal.h"
#include "state.h"

enum {
    RASTERIZER_SCISSOR_ENABLED = 0xC,
};

enum {
    RASTERIZER_SCISSOR_RECTANGLE = 0x18,
};

/* bind clipping with each RasterizerState3DS material draw, native rectangle conversion accounts for the rotated
   framebuffer and target size */
using BindRasterizerFn = void (*)(void *, void *);
using ConvertScissorFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, float, float, float, float);

constinit static NuMC3DS_Hook rasterizer_hook{};
constinit static void *current_context{};
constinit static u32 current_rectangle[4]{};
constinit static int current_enabled{};
constinit static UiNativeClipScope *active_clip{};

static void apply_clip(void *rasterizer, void *context) {
    u8 *state = static_cast<u8 *>(rasterizer);
    u32 original_rectangle[4];
    u32 clipped_rectangle[4];
    u8 original_enabled = state[RASTERIZER_SCISSOR_ENABLED];
    cp(original_rectangle, state + RASTERIZER_SCISSOR_RECTANGLE, sizeof(original_rectangle));
    state[RASTERIZER_SCISSOR_ENABLED] = 1;
    UiRect rectangle = active_clip->rectangle;
    (reinterpret_cast<ConvertScissorFn>(SEAM_RasterizerState3DS_convertScissor))(
        rasterizer, context, static_cast<float>(rectangle.x), static_cast<float>(rectangle.y),
        static_cast<float>(rectangle.width), static_cast<float>(rectangle.height));
    cp(clipped_rectangle, state + RASTERIZER_SCISSOR_RECTANGLE, sizeof(clipped_rectangle));
    if (original_enabled) {
        for (unsigned axis = 0; axis < 2; axis++) {
            u32 start =
                clipped_rectangle[axis] > original_rectangle[axis] ? clipped_rectangle[axis] : original_rectangle[axis];
            u32 clipped_end = clipped_rectangle[axis] + clipped_rectangle[axis + 2];
            u32 original_end = original_rectangle[axis] + original_rectangle[axis + 2];
            u32 end = clipped_end < original_end ? clipped_end : original_end;
            clipped_rectangle[axis] = start;
            clipped_rectangle[axis + 2] = end > start ? end - start : 0;
        }
    }
    state[RASTERIZER_SCISSOR_ENABLED] = original_enabled;
    cp(state + RASTERIZER_SCISSOR_RECTANGLE, original_rectangle, sizeof(original_rectangle));
    (reinterpret_cast<void (*)(int)>(SEAM_nn_gd_RasterizerStage_EnableScissor))(1);
    (reinterpret_cast<void (*)(const u32 *)>(SEAM_nn_gd_RasterizerStage_SetScissor))(clipped_rectangle);
}

static void on_bind_rasterizer(void *rasterizer, void *context) {
    (reinterpret_cast<BindRasterizerFn>(rasterizer_hook.trampoline))(rasterizer, context);
    current_context = context;
    current_enabled = (static_cast<u8 *>(rasterizer))[RASTERIZER_SCISSOR_ENABLED] != 0;
    cp(current_rectangle, reinterpret_cast<u8 *>((static_cast<UiRasterizerView *>(rasterizer))->scissor_rectangle),
       sizeof(current_rectangle));
    if (active_clip) {
        apply_clip(rasterizer, context);
    }
}

int ui_native_clip_install() {
    if (rasterizer_hook.trampoline) {
        return 1;
    }
    rasterizer_hook.target = SEAM_RasterizerState3DS_bind;
    rasterizer_hook.replacement = reinterpret_cast<u32>(on_bind_rasterizer);
    rasterizer_hook.expected[0] = 0xE3A02000u;
    rasterizer_hook.expected[1] = 0xE1A00000u;
    return s->host.install_hook(&rasterizer_hook) == 0;
}

static void apply_current_clip() {
    u8 rasterizer[0x28];
    if (current_context) {
        /* native clip materials can bind stack rasterizers, copy their values during binding */
        zero(rasterizer, sizeof(rasterizer));
        rasterizer[RASTERIZER_SCISSOR_ENABLED] = static_cast<u8>(current_enabled);
        cp(rasterizer + RASTERIZER_SCISSOR_RECTANGLE, current_rectangle, sizeof(current_rectangle));
        apply_clip(rasterizer, current_context);
    }
}

UiNativeClipScope::UiNativeClipScope(UiRect viewport) {
    UiNativeClipScope *scope = this;
    scope->previous = active_clip;
    if (active_clip) {
        UiRect parent = active_clip->rectangle;
        int right = viewport.x + viewport.width;
        int bottom = viewport.y + viewport.height;
        if (right > parent.x + parent.width) {
            right = parent.x + parent.width;
        }
        if (bottom > parent.y + parent.height) {
            bottom = parent.y + parent.height;
        }
        if (viewport.x < parent.x) {
            viewport.x = parent.x;
        }
        if (viewport.y < parent.y) {
            viewport.y = parent.y;
        }
        viewport.width = right > viewport.x ? right - viewport.x : 0;
        viewport.height = bottom > viewport.y ? bottom - viewport.y : 0;
    }
    scope->rectangle = viewport;
    active_clip = scope;
    apply_current_clip();
}

UiNativeClipScope::~UiNativeClipScope() {
    UiNativeClipScope *scope = this;
    if (active_clip != scope) {
        return;
    }
    active_clip = scope->previous;
    if (active_clip) {
        apply_current_clip();
        return;
    }
    (reinterpret_cast<void (*)(int)>(SEAM_nn_gd_RasterizerStage_EnableScissor))(current_enabled);
    if (current_enabled) {
        (reinterpret_cast<void (*)(const u32 *)>(SEAM_nn_gd_RasterizerStage_SetScissor))(current_rectangle);
    }
}
