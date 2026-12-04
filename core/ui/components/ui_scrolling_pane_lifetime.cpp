#include "ui_scrolling_pane_lifetime.h"
#include "../../hook_manager.h"
#include "../../seams.h"

enum {
    PANE_LISTENER_OWNER = 0x1C,
};

struct PaneCall {
    void *pane;
    void *pending_listener;
    PaneCall *previous;
};

constinit static PaneCall *active_call{};
constinit static NuMC3DS_Hook render_hook{}, advance_hook{}, position_hook{}, listener_hook{};

static void on_position_changed(void *listener) {
    void *pane = *reinterpret_cast<void **>(static_cast<unsigned char *>(listener) + PANE_LISTENER_OWNER);
    for (PaneCall *call = active_call; call; call = call->previous) {
        if (call->pane == pane) {
            /* Rebuilding this container can delete its pane, its native caller
               must finish using the pane before that callback runs */
            call->pending_listener = listener;
            return;
        }
    }
    (reinterpret_cast<void (*)(void *)>(listener_hook.trampoline))(listener);
}

static void finish_call(PaneCall *call) {
    active_call = call->previous;
    if (call->pending_listener) {
        on_position_changed(call->pending_listener);
    }
}

static void on_render(void *pane, void *game, unsigned x, unsigned y, float interpolation) {
    PaneCall call = {pane, nullptr, active_call};
    active_call = &call;
    (reinterpret_cast<void (*)(void *, void *, unsigned, unsigned, float)>(render_hook.trampoline))(pane, game, x, y,
                                                                                                    interpolation);
    finish_call(&call);
}

static void on_advance(void *pane) {
    PaneCall call = {pane, nullptr, active_call};
    active_call = &call;
    (reinterpret_cast<void (*)(void *)>(advance_hook.trampoline))(pane);
    finish_call(&call);
}

static void on_set_position(void *pane, float position) {
    PaneCall call = {pane, nullptr, active_call};
    active_call = &call;
    (reinterpret_cast<void (*)(void *, float)>(position_hook.trampoline))(pane, position);
    finish_call(&call);
}

int ui_scrolling_pane_lifetime_install() {
    int result = hook_install_pair(&render_hook, SEAM_ScrollingPane_render, on_render, 0xE92D4FFFu, 0xE1A06000u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&advance_hook, SEAM_ScrollingPane_advanceAnimation, on_advance, 0xE92D4010u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result =
        hook_install_pair(&position_hook, SEAM_ScrollingPane_setScrollT, on_set_position, 0xEDDF0A2Bu, 0xE92D4010u);
    if (result) {
        return result;
    }
    return hook_install_pair(&listener_hook, SEAM_ScrollGuiElementContainer_scrollPositionChanged, on_position_changed,
                             0xE5301060u, 0xE5911024u);
}
