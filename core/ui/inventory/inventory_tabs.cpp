#include "inventory_tabs.h"
#include "../../rt.h"

namespace {
struct NativeTab {
    u8 reserved00[8];
    int x;
    int y;
};

struct TabbedInventoryView {
    u8 reserved00[0x188];
    NativeTab *const *begin;
    NativeTab *const *end;
};

static_assert(offsetof(NativeTab, x) == 8);
static_assert(offsetof(NativeTab, y) == 12);
static_assert(offsetof(TabbedInventoryView, begin) == 0x188);
static_assert(offsetof(TabbedInventoryView, end) == 0x18C);
constexpr int tab_width = 36;
constexpr int tab_height = 37;

const TabbedInventoryView *tabs_for(void *screen) {
    const u32 vtable = *static_cast<const u32 *>(screen);
    if (vtable != SEAM_ContainerCreativeScreen_vtable && vtable != SEAM_ContainerInventoryScreen_vtable) {
        return nullptr;
    }
    const auto *tabs = static_cast<const TabbedInventoryView *>(screen);
    return tabs->begin && tabs->end ? tabs : nullptr;
}

const NativeTab *tab_for(void *screen, int index) {
    const auto *tabs = tabs_for(screen);
    return tabs && index >= 0 && index < tabs->end - tabs->begin ? tabs->begin[index] : nullptr;
}
}  // namespace

int inventory_tab_at(void *screen, float x, float y) {
    const auto *tabs = tabs_for(screen);
    if (tabs) {
        for (int index = 0; index < tabs->end - tabs->begin; index++) {
            const auto *tab = tabs->begin[index];
            if (tab && x >= tab->x && x < tab->x + tab_width && y >= tab->y && y < tab->y + tab_height) {
                return index;
            }
        }
    }
    return -1;
}

int inventory_tab_nearest(void *screen, float x) {
    const auto *tabs = tabs_for(screen);
    int nearest = -1;
    float best_distance = 0.f;
    if (tabs) {
        for (int index = 0; index < tabs->end - tabs->begin; index++) {
            const auto *tab = tabs->begin[index];
            if (!tab) {
                continue;
            }
            const float dx = x - (tab->x + tab_width / 2);
            const float distance = dx * dx;
            if (nearest < 0 || distance < best_distance) {
                nearest = index;
                best_distance = distance;
            }
        }
    }
    return nearest;
}

int inventory_tab_neighbor(void *screen, int index, int direction) {
    const auto *tabs = tabs_for(screen);
    if (tabs) {
        for (int next = index + direction; next >= 0 && next < tabs->end - tabs->begin; next += direction) {
            if (tabs->begin[next]) {
                return next;
            }
        }
    }
    return -1;
}

bool inventory_tab_center(void *screen, int index, float &x, float &y) {
    const auto *tab = tab_for(screen, index);
    if (!tab) {
        return false;
    }
    x = static_cast<float>(tab->x + tab_width / 2);
    y = static_cast<float>(tab->y + tab_height / 2);
    return true;
}

void inventory_tab_activate(void *screen, int index) {
    const auto *tab = tab_for(screen, index);
    if (tab) {
        reinterpret_cast<int (*)(void *, int, int)>(SEAM_InventoryTab_pointerSelect)(
            const_cast<NativeTab *>(tab), tab->x + tab_width / 2, tab->y + tab_height / 2);
    }
}
