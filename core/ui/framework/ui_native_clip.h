#ifndef NUMC3DS_UI_NATIVE_CLIP_H
#define NUMC3DS_UI_NATIVE_CLIP_H
#include "ui_layout_math.h"
struct UiNativeClipScope {
    explicit UiNativeClipScope(UiRect viewport);
    ~UiNativeClipScope();
    UiNativeClipScope(const UiNativeClipScope &) = delete;
    UiNativeClipScope &operator=(const UiNativeClipScope &) = delete;
    UiNativeClipScope *previous;
    UiRect rectangle;
};
int ui_native_clip_install();
#endif
