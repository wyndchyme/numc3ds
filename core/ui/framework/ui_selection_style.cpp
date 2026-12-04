#include "../../seams.h"
#include "ui_selection_style.h"
#include "hook_manager.h"
#include "ui_types.h"
#include "ui_native_clip.h"

constinit static NuMC3DS_Hook scroll_render{}, outline{};
constinit static const UiContainerView *rendering_container{};
struct SelectionPass {
    SelectionPass *previous;
    void *element;
    int offset;
};
constinit static SelectionPass *selection_pass{};

/* ScrollGuiElementContainer calls the child's outline at 0042BD90,
   after rendering the widget and before releasing the pane's clip */
enum { SCROLL_CHILD_OUTLINE_RETURN = SEAM_ScrollGuiElementContainer_childOutlineReturn };

static void on_scroll_render(void *container, void *game, int x, int y, unsigned mask) {
    const UiContainerView *previous = rendering_container;
    SelectionPass pass = {selection_pass, nullptr, 0};
    selection_pass = &pass;
    rendering_container = static_cast<const UiContainerView *>(container);
    (reinterpret_cast<void (*)(void *, void *, int, int, unsigned)>(scroll_render.trampoline))(container, game, x, y,
                                                                                               mask);
    rendering_container = previous;
    selection_pass = pass.previous;
    if (pass.element) {
        const UiElementView *viewport = static_cast<const UiElementView *>(container);
        {
            UiNativeClipScope clip(UiRect{viewport->x, viewport->y, viewport->width, viewport->height});
            (reinterpret_cast<void (*)(void *, int)>(outline.trampoline))(pass.element, pass.offset);
        }
    }
}

static void on_outline(void *element, int offset) {
    if (!element || *static_cast<void **>(element) == reinterpret_cast<void *>(SEAM_GuiText_vtable)) {
        return;
    }
    if (rendering_container && reinterpret_cast<u32>(__builtin_return_address(0)) != SCROLL_CHILD_OUTLINE_RETURN) {
        const UiSharedVector *children = &rendering_container->children;
        for (const UiShared *child = children->begin; child && child < children->end; child++) {
            if (child->object == element) {
                return;
            }
        }
    }
    if (selection_pass) {
        selection_pass->element = element;
        selection_pass->offset = offset;
        return;
    }
    (reinterpret_cast<void (*)(void *, int)>(outline.trampoline))(element, offset);
}

int ui_selection_style_install_hooks() {
    if (!ui_native_clip_install()) {
        return -1;
    }
    int result = hook_install_pair(&scroll_render, SEAM_ScrollGuiElementContainer_render, on_scroll_render, 0xE92D4FFFu,
                                   0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_pair(&outline, SEAM_GuiElement_drawOutline, on_outline, 0xE92D4010u, 0xE5902010u);
}
