#ifndef NUMC3DS_UI_SEAM_BRIDGE_H
#define NUMC3DS_UI_SEAM_BRIDGE_H

#include "game_types.h"
#include "rt.h"
#include "seams.h"
#include "ui_types.h"

/* Typed calls into the native UI using the MC3DS 1.9.19 executable's calling conventions */

static inline void *ui_seam_heap_alloc(u32 size) {
    return (reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector))(
        size, reinterpret_cast<void *>(SEAM_game_alloc_selector));
}

static inline void ui_seam_string_init(void *str_obj, const char *text) {
    u32 scratch = 0;
    (reinterpret_cast<StrCtor>(SEAM_StrCtor))(str_obj, text ? text : "", &scratch);
}

static inline void ui_seam_string_assign(void *dst_str, const void *src_str) {
    (reinterpret_cast<StrAssign>(SEAM_StrAssign))(dst_str, src_str);
}

static inline void ui_seam_string_destroy(void *str_obj) {
    (reinterpret_cast<StrDtor>(SEAM_StrDtor))(str_obj);
}

static inline void ui_seam_string_set(void *dst_str, const char *text) {
    u32 temp = 0;
    ui_seam_string_init(&temp, text);
    ui_seam_string_assign(dst_str, &temp);
    ui_seam_string_destroy(&temp);
}

static inline void ui_seam_play_click_sound(void *game) {
    if (game) {
        (reinterpret_cast<GamePlaySoundFn2>(SEAM_MinecraftGame_playSound))(game, SEAM_UiButtonClickSoundHash, 1.0f,
                                                                           1.0f);
    }
}

static inline int ui_seam_text_width(void *font, const void *gstd_str, float scale) {
    return font ? (reinterpret_cast<TextWidth>(SEAM_TextWidth))(font, const_cast<void *>(gstd_str), 0, scale) : 0;
}

static inline void ui_seam_draw_text(void *font, float x, float y, float shadow_offset, const void *gstd_str,
                                     const Color *color) {
    if (font && gstd_str) {
        (reinterpret_cast<DrawText>(SEAM_DrawText))(font, x, y, shadow_offset, gstd_str, color, 0, 0u);
    }
}

static inline void ui_seam_fill_rect(void *screen, int x1, int y1, int x2, int y2, const Color *color) {
    (reinterpret_cast<FillRect>(SEAM_FillRect))(screen, x1, y1, x2, y2, color);
}

static inline void *ui_seam_control_alloc() {
    return (reinterpret_cast<ControlAlloc>(SEAM_ControlAlloc))();
}

static inline void ui_seam_control_lock(void *control) {
    (reinterpret_cast<ControlFn>(SEAM_ControlLock))(control);
}

static inline void ui_seam_control_unlock(void *control) {
    (reinterpret_cast<ControlFn>(SEAM_ControlUnlock))(control);
}

static inline void ui_seam_control_reference(void *control) {
    (reinterpret_cast<ControlFn>(SEAM_ControlReference))(control);
}

static inline int ui_seam_control_release(void *control) {
    return (reinterpret_cast<int (*)(void *)>(SEAM_ControlRelease))(control);
}

static inline void ui_seam_shared_push(UiSharedVector *vector, UiShared *shared) {
    (reinterpret_cast<PushFn>(SEAM_SharedPush))(vector, reinterpret_cast<Shared *>(shared));
}

static inline void ui_seam_shared_release(UiShared *shared) {
    if (shared && shared->control) {
        (reinterpret_cast<ReleaseFn>(SEAM_SharedRelease))(reinterpret_cast<Shared *>(shared));
    }
}

static inline void *ui_seam_gui_button_ctor(void *mem, void *game, int id, int x, int y, int width, int height,
                                            const char *label) {
    return (reinterpret_cast<GuiButtonCtor>(SEAM_GuiButton_ctor))(mem, game, id, x, y, width, height, label, 0,
                                                                  0x7FFFFFFF);
}

static inline void ui_seam_gui_button_build_background(void *button) {
    (reinterpret_cast<GuiButtonBuildBackground>(SEAM_GuiButton_buildBackground))(button);
}

static inline void ui_seam_nine_patch_set_size(void *nine_patch, float width, float height) {
    if (nine_patch) {
        (reinterpret_cast<NinePatchSetSizeFn>(SEAM_NinePatchLayer_setSize))(nine_patch, width, height);
    }
}

#endif
