#include "ui_screen_stack.h"

#include <cstddef>

#include "hook_manager.h"
#include "seams.h"
#include "ui_types.h"
#include "../inventory/inventory_close.h"

namespace {

struct ScreenStackView {
    UiSharedVector screens;
    UiSharedVector pending_pushes;
    int pending_pops;
};

static_assert(offsetof(ScreenStackView, screens) == 0);
static_assert(offsetof(ScreenStackView, pending_pops) == 0x18);

constinit NuMC3DS_Hook pending_requests_hook{};

int process_pending_requests(ScreenStackView *stack) {
    if (stack->pending_pops > 0) {
        const auto depth = stack->screens.end - stack->screens.begin;
        // Screen transitions can queue the replacement after requesting the pop
        const bool keep_top = depth > 0 && stack->pending_pushes.begin == stack->pending_pushes.end;
        const auto limit = depth - keep_top;
        if (stack->pending_pops > limit) {
            stack->pending_pops = static_cast<int>(limit);
        }
    }
    inventory_close_before_pops(stack, stack->screens.begin, stack->screens.end, stack->pending_pops,
                                stack->pending_pushes.begin != stack->pending_pushes.end);
    return reinterpret_cast<int (*)(ScreenStackView *)>(pending_requests_hook.trampoline)(stack);
}

}  // namespace

int ui_screen_stack_install() {
    return hook_install_pair(&pending_requests_hook, SEAM_ScreenStack_processPendingRequests, process_pending_requests,
                             0xE92D4FF0u, 0xE1A04000u);
}
