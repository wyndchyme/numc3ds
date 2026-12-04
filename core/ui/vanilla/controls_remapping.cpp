#include "ui/framework/ui_types.h"
#include "controls_remapping.h"
#include "old3ds_camera_options.h"
#include "options_registry.h"
#include "ui_controls.h"
#include "ui_control_metrics.h"
#include "ui_remap_button.h"
#include "ui_warning_dialog.h"
#include "ui_scrolling_pane.h"
#include "ui_localize.h"
#include "ui_option_row.h"
#include "ui_runtime.h"
#include "input/remapping_layout.h"
#include "input/controller_buttons.h"
#include "input/binding_capture.h"
#include "input/controller_mapping.h"
#include "hook_manager.h"

enum {
    CONTAINER_CENTER_ROWS = 0x8E,
    SCREEN_HORIZONTAL_NAVIGATION = 0x104,
};

enum { ACTION_COUNT = 19, FIRST_ID = 12000, RESET_ALL_ID = 12101 };

constinit static UiControlSpec specs[ACTION_COUNT * 2 + 1 + OLD3DS_CAMERA_OPTION_CAPACITY]{};
static_assert(sizeof(specs) / sizeof(specs[0]) <= UI_CONTROL_CAPACITY, "Controls page exceeds control storage");
constinit static unsigned spec_total{};
constinit static unsigned camera_rows{};
constinit static UiControlSet controls{};
constinit static void *owner{}, *options{};
constinit static unsigned native_rows{};
constinit static int active_category{};
constinit static int changed{};
static int capturing = -1;
constinit static UiWarningDialog *reset_prompt{};
constinit static void *paired_container{};
constinit static u8 native_center_rows{};
constinit static u8 native_horizontal_navigation{};

static void *client_input() {
    void *client = owner ? ui_screen_client(owner) : nullptr;
    return client ? (reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getClientInputHandler))(client) : nullptr;
}

static void refresh() {
    GamePadRemappingLayout *layout = remapping_layout(options);
    char label[96];
    for (unsigned i = 0; i < ACTION_COUNT; i++) {
        Keymapping *entry = layout ? remapping_find(&layout->current, remapping_slot_action(i)) : nullptr;
        int key = entry && entry->keys.begin && entry->keys.begin < entry->keys.end ? *entry->keys.begin : 0;
        const ControllerButton *button = controller_button(key);
        ui_localized_label(label, sizeof(label), button ? button->name_key : "controllerLayoutScreen.unassigned",
                           button ? button->name : "Unassigned");
        if (capturing == static_cast<int>(i)) {
            char active[100];
            unsigned length = 0;
            append(active, sizeof(active), &length, "> ");
            append(active, sizeof(active), &length, label);
            append(active, sizeof(active), &length, " <");
            ui_remap_button_set(ui_controls_find(&controls, FIRST_ID + i * 2), -1, active);
        } else {
            ui_remap_button_set(ui_controls_find(&controls, FIRST_ID + i * 2), button ? button->glyph : -1, label);
        }
    }
    if (camera_rows) {
        old3ds_camera_options_refresh(&controls);
    }
}

static void captured(void *) {
    changed = 1;
    capturing = -1;
    refresh();
}

static void press_action(void *, void *button) {
    int id = ui_button_id(button) - FIRST_ID;
    if (id < 0 || id >= ACTION_COUNT * 2) {
        return;
    }
    if (id & 1) {
        remapping_reset_action(options, remapping_slot_action(id / 2));
        changed = 1;
    } else {
        binding_capture_begin(client_input(), options, remapping_slot_action(id / 2), captured, nullptr);
        if (binding_capture_active()) {
            capturing = id / 2;
        }
    }
    refresh();
}

static void confirm_reset(void *context, UiWarningDialogChoice choice) {
    reset_prompt = nullptr;
    if (choice == UI_WARNING_YES && context == owner && owner) {
        remapping_reset_all(options);
        changed = 1;
        refresh();
    }
}
static void press_reset_all(void *screen, void *) {
    if (reset_prompt) {
        return;
    }
    reset_prompt = ui_warning_dialog_open(screen, "controllerLayoutScreen.confirmation.reset",
                                          "Reset all buttons to default?", confirm_reset, screen);
}

static void restore_alignment() {
    if (paired_container) {
        *(static_cast<u8 *>(paired_container) + CONTAINER_CENTER_ROWS) = native_center_rows;
        *(static_cast<u8 *>(owner) + SCREEN_HORIZONTAL_NAVIGATION) = native_horizontal_navigation;
    }
    paired_container = nullptr;
}

static void terminate() {
    binding_capture_end();
    capturing = -1;
    if (changed && owner) {
        controller_mapping_rebind(ui_screen_game(owner), client_input());
    }
    changed = 0;
}

void controls_remapping_build(void *screen) {
    if (owner) {
        terminate();
    }
    restore_alignment();
    ui_controls_destroy(&controls);
    owner = screen;
    options = (reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getOptions))(ui_screen_game(screen));
    active_category = 0;
    UiSharedVector *input = &(static_cast<UiOptionsScreenView *>(screen))->input_rows;
    native_rows = input->begin ? input->end - input->begin : 0;
    UiSharedVector *categories = &(static_cast<UiOptionsScreenView *>(screen))->category_buttons;
    UiElementView *sample = static_cast<UiElementView *>(categories->begin && categories->begin < categories->end
                                                             ? ui_option_item_first_child(categories->begin[0].object)
                                                             : nullptr);
    if (!sample || !remapping_layout(options)) {
        return;
    }
    int width = sample->width;
    int height = sample->height;
    void *container = ui_grid_screen_container(screen);
    int gap = container ? (static_cast<UiContainerView *>(container))->row_gap : 0;
    zero(specs, sizeof(specs));
    camera_rows = old3ds_camera_options_count();
    spec_total = ACTION_COUNT * 2 + 1 + camera_rows;
    for (unsigned i = 0; i < ACTION_COUNT; i++) {
        specs[i * 2] = UiControlSpec{.id = static_cast<int>(FIRST_ID + i * 2),
                                     .kind = UI_CTRL_REMAP,
                                     .label_text = "",
                                     .width = (width - gap) * 7 / 10,
                                     .height = height,
                                     .visible = 1,
                                     .on_press = press_action};
        specs[1 + i * 2] = UiControlSpec{.id = static_cast<int>(FIRST_ID + i * 2 + 1),
                                         .kind = UI_CTRL_GRID_BUTTON,
                                         .label_key = "controls.reset",
                                         .label_text = "Reset",
                                         .width = width - gap - (width - gap) * 7 / 10,
                                         .height = height,
                                         .visible = 1,
                                         .on_press = press_action};
    }
    specs[ACTION_COUNT * 2] = UiControlSpec{.id = RESET_ALL_ID,
                                            .kind = UI_CTRL_GRID_BUTTON,
                                            .label_key = "controllerLayoutScreen.resetAllBindings",
                                            .label_text = "Reset All Buttons",
                                            .width = width,
                                            .height = height,
                                            .visible = 1,
                                            .on_press = press_reset_all};
    if (camera_rows) {
        old3ds_camera_options_describe(&specs[ACTION_COUNT * 2 + 1], width, height);
    }
    controls.specs = specs;
    controls.spec_count = spec_total;
    if (ui_controls_build(screen, &controls) < 0) {
        return;
    }
    for (unsigned i = 0; i < controls.instance_count; i++) {
        (static_cast<UiButtonView *>(controls.instances[i].object))->drop_shadow = 0;
    }
    if (camera_rows && !old3ds_camera_options_append(&controls, input)) {
        goto failed;
    }
    for (unsigned i = 0; i < ACTION_COUNT; i++) {
        const char *action = remapping_slot_action(i);
        void *row = nullptr;
        void *reset_row = nullptr;
        if (!options_append_control_row(&controls, input, FIRST_ID + i * 2, action, action, &row) ||
            !options_append_control_row(&controls, input, FIRST_ID + i * 2 + 1, nullptr, "", &reset_row)) {
            goto failed;
        }
        if (!i) {
            ui_option_row_set_section(row, "options.controllerLayout", "Controller Layout");
            ui_option_row_set_section(reset_row, "", "");
        }
    }
    if (!options_append_unlabeled_control_row(&controls, input, RESET_ALL_ID, nullptr)) {
        goto failed;
    }
    refresh();
    return;

failed:
    ui_controls_destroy(&controls);
    while (input->begin && static_cast<unsigned>(input->end - input->begin) > native_rows) {
        ui_shared_release(--input->end);
    }
}

void controls_remapping_before_select(void *screen, int category) {
    if (screen != owner) {
        return;
    }
    restore_alignment();
    if (active_category == 2 && category != 2) {
        terminate();
    }
}

void controls_remapping_select(void *screen, int category) {
    if (screen != owner) {
        return;
    }
    active_category = category;
    if (category != 2 || controls.instance_count != spec_total) {
        return;
    }
    void *container = ui_grid_screen_container(screen);
    UiIntVector *rows = ui_grid_screen_row_widths(screen);
    if (!container || ui_container_child_count(container) != native_rows + controls.instance_count) {
        return;
    }
    paired_container = container;
    native_center_rows = (static_cast<UiContainerView *>(container))->center_rows;
    native_horizontal_navigation = (static_cast<UiScreenView *>(screen))->horizontal_navigation;
    (static_cast<UiContainerView *>(container))->center_rows = 0;
    (static_cast<UiScreenView *>(screen))->horizontal_navigation = 1;
    rows->end = rows->begin;
    ui_controls_relocalize(&controls);
    refresh();
    for (unsigned i = 0; i < native_rows; i++) {
        ui_int_vector_push(rows, 1);
    }
    for (unsigned i = 0; i < camera_rows; i++) {
        ui_int_vector_push(rows, 1);
    }
    for (unsigned i = 0; i < ACTION_COUNT; i++) {
        ui_container_bvec_set(container, native_rows + camera_rows + i * 2, 0);
        ui_int_vector_push(rows, 2);
    }
    ui_int_vector_push(rows, 1);
    (reinterpret_cast<void (*)(void *)>(SEAM_ScrollGuiElementContainer_rebuildLayout))(container);
    ui_grid_screen_select_child(screen, 0);
}

int controls_remapping_dispatch(void *screen, void *button) {
    if (screen != owner) {
        return 0;
    }
    if (binding_capture_active()) {
        return 1;
    }
    return ui_controls_dispatch(&controls, button);
}

void controls_remapping_destroy(void *screen) {
    if (screen == owner) {
        restore_alignment();
        if (reset_prompt) {
            ui_warning_dialog_cancel(reset_prompt);
        }
        terminate();
        ui_controls_destroy(&controls);
        owner = options = nullptr;
    }
}
