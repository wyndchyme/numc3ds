#include "ui_grid_button_render.h"
#include "ui_types.h"
#include "seams.h"

int ui_grid_button_patch_render(UiNativeVtable *vtable) {
    return ui_native_vtable_patch(vtable, 0x6C / 4, reinterpret_cast<void *>(SEAM_GuiElement_drawOutline), nullptr);
}
