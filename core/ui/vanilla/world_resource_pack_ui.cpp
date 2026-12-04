#include "world_resource_pack_ui.h"
#include "world_settings_ui.h"
#include "ui_controls.h"
#include "ui_grid_row.h"
#include "ui_control_metrics.h"
#include "ui_warning_dialog.h"
#include "ui/screens/resource_packs/resource_pack_screen.h"
#include "resourcepack/world_pack_service.h"
#include "world_transfer/world_transfer_ui.h"
#include "state.h"

enum { WORLD_RESOURCE_PACKS = 0x3F6, WORLD_BEHAVIOR_PACKS };

static void pressed(void *screen, void *control);
static UiControlSpec specs[] = {{.id = WORLD_RESOURCE_PACKS,
                                 .kind = UI_CTRL_GRID_BUTTON,
                                 .label_key = "menu.resourcepacks",
                                 .label_text = "Resource Packs",
                                 .height = UI_SETTINGS_BUTTON_HEIGHT,
                                 .visible = 1,
                                 .screen_mask = UI_SCREEN_GRID_ITEM,
                                 .on_press = pressed},
                                {.id = WORLD_BEHAVIOR_PACKS,
                                 .kind = UI_CTRL_GRID_BUTTON,
                                 .label_key = "menu.behaviors",
                                 .label_text = "Behavior Packs",
                                 .height = UI_SETTINGS_BUTTON_HEIGHT,
                                 .visible = 1,
                                 .screen_mask = UI_SCREEN_GRID_ITEM,
                                 .on_press = pressed}};
static UiControlSet controls = {.specs = specs, .spec_count = 2};
constinit static void *owner{};
constinit static int ready{};
constinit static NuMC3DS_Hook destructor{};

static void pressed(void *screen, void *control) {
    int behavior = control == ui_controls_find(&controls, WORLD_BEHAVIOR_PACKS);
    if (!ready || !(behavior ? resource_pack_screen_show_behavior(screen) : resource_pack_screen_show(screen))) {
        ui_warning_dialog_open(screen, "disconnectionScreen.resourcePack", "", nullptr, nullptr);
    }
}

void world_resource_pack_ui_setup(void *screen, int edit) {
    UiWorldSettingsScreenView *view = static_cast<UiWorldSettingsScreenView *>(screen);
    void *grid = view->option_grid.control ? view->option_grid.object : nullptr;
    if (!grid) {
        return;
    }
    void *carousel = (static_cast<UiWorldSettingsScreenView *>(screen))->pack_carousel;
    if (carousel) {
        ui_grid_remove_row_containing(grid, &view->row_widths, carousel);
        ui_element_set_visible(carousel, 0);
        ui_screen_remove_button(screen, carousel);
    }
    if (owner != screen) {
        char world[WT_FS_MAX_PATH] = "";
        int valid = !edit || wt_fs_join(world, sizeof(world), "extdata:/minecraftWorlds", wt_ui_world_id(screen));
        int pack = (static_cast<UiWorldSettingsScreenView *>(screen))->pack_id;
        if (!edit && (static_cast<UiWorldSettingsScreenView *>(screen))->template_active) {
            int template_kind = (static_cast<UiWorldSettingsScreenView *>(screen))->template_kind;
            if (template_kind == 1) {
                pack = 5;
            } else if (template_kind == 2) {
                pack = 8;
            }
        }
        ready = valid && world_pack_service_edit(ui_screen_game(screen), edit ? world : nullptr, pack);
        owner = screen;
    }
    ui_controls_destroy(&controls);
    UiSharedVector *children = &(static_cast<UiContainerView *>(grid))->children;
    UiElementView *reference = nullptr;
    unsigned index = 0;
    unsigned count = children->begin ? children->end - children->begin : 0;
    for (int *row = view->row_widths.begin; row && row < view->row_widths.end; row++) {
        if (*row <= 0 || static_cast<unsigned>(*row) > count - index) {
            return;
        }
        if (*row == 2) {
            reference = static_cast<UiElementView *>(children->begin[index + 1].object);
            break;
        }
        index += *row;
    }
    if (!reference) {
        return;
    }
    specs[0].width = reference->width;
    specs[1].width = reference->width;
    if (ui_controls_build(screen, &controls) < 0) {
        return;
    }
    const UiShared *button = ui_controls_shared(&controls, WORLD_RESOURCE_PACKS);
    if (!ui_grid_append_action(screen, grid, &view->row_widths, button)) {
        return;
    }
    button = ui_controls_shared(&controls, WORLD_BEHAVIOR_PACKS);
    if (!ui_grid_append_action(screen, grid, &view->row_widths, button)) {
        return;
    }
    relayout_world_options(screen, grid);
}

int world_resource_pack_ui_pressed(void *screen, void *event) {
    return controls.screen == screen && ui_controls_dispatch(&controls, event);
}

static void *destroy(void *screen) {
    if (owner == screen) {
        ui_controls_destroy(&controls);
        owner = nullptr;
        ready = 0;
    }
    return (reinterpret_cast<void *(*)(void *)>(destructor.trampoline))(screen);
}

int world_resource_pack_ui_install() {
    destructor.target = SEAM_WorldSettingsScreen_dtor;
    destructor.replacement = reinterpret_cast<u32>(destroy);
    destructor.expected[0] = 0xE92D41F0u;
    destructor.expected[1] = 0xE1A04000u;
    return s->host.install_hook(&destructor);
}
