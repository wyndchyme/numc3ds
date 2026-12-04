#ifndef NUMC3DS_UI_TYPES_H
#define NUMC3DS_UI_TYPES_H

#include "rt.h"

enum {
    UI_SCREEN_TOP = 0x40,
    UI_SCREEN_BOTTOM = 0x80,
    UI_SCREEN_BOTH = UI_SCREEN_TOP | UI_SCREEN_BOTTOM,
};

enum {
    SCREEN_BUTTON_OWNER_OFFSET = 0x0C,
    GAME_SMALL_FONT_OFFSET = 0x5C,
    CONTAINER_BIT_VECTOR_WORDS_OFFSET = 0x44,
    GRID_SCREEN_CONTAINER_OFFSET = 0x94,
    GRID_SCREEN_ROW_WIDTHS_OFFSET = 0x9C,
    GRID_SCREEN_SELECTED_CHILD_OFFSET = 0xA8,
    GRID_SCREEN_IS_ACTIVE_OFFSET = 0xB4,
    GRID_SCREEN_SELECTED_ROW_OFFSET = 0xB8,
    GRID_SCREEN_SELECTED_COL_OFFSET = 0xBC,
    SCREEN_CHOOSER_CLIENT_OFFSET = 0x04,
    SHARED_COUNT_USE_COUNT_OFFSET = 0x08,
};

struct UiShared {
    void *object, *control;
};
struct UiSharedVector {
    UiShared *begin, *end, *capacity;
};
struct UiIntVector {
    int *begin, *end, *capacity;
};

struct UiElementView {
    void *vtable;
    void *secondary_vtable;
    u8 active;
    u8 visible;
    u8 reserved0a[2];
    int x, y, width, height;
    u8 reserved1c[0x14];
    u8 selected;
    u8 reserved31[3];
    int screen_mask;
};

struct UiButtonView {
    UiElementView element;
    u8 background_mode;
    u8 reserved39[3];
    Color normal_label;
    Color pressed_label;
    Color inactive_label;
    u8 reserved6c[4];
    u32 label;
    void *game;
    int id;
    u8 visual_press_on_drag;
    u8 dragging;
    u8 hidden_from_screen_pass;
    u8 flag7f;
    u32 drop_shadow;
    void *owner;
    int cached_label_width;
    u8 reserved8c[0x0C];
    void *normal_background;
    void *pressed_background;
    void *inactive_background;
};

struct UiNinePatchQuad {
    float x1, x2, y1, y2, z, u1, u2, v1, v2;
};

struct UiNinePatchLayerView {
    u8 reserved00[0x38];
    float width, height;
    u8 reserved40[0x38];
    u8 texture[0x20];
    u32 hidden_quads;
    UiNinePatchQuad quads[9];
};

struct UiSwitchButtonView {
    u8 reserved00[0x98];
    u8 texture[0x20];
    u8 reservedb8[0x8];
    float source_size[2];
    int source[4];
    u8 reservedd8[0x4];
    Color locked_color;
    u8 reservedec[0x8];
    void *option_key;
    u8 enabled;
};

static_assert(offsetof(UiSwitchButtonView, texture) == 0x98, "UiSwitchButtonView.texture");
static_assert(offsetof(UiSwitchButtonView, source_size) == 0xC0, "UiSwitchButtonView.source_size");
static_assert(offsetof(UiSwitchButtonView, source) == 0xC8, "UiSwitchButtonView.source");
static_assert(offsetof(UiSwitchButtonView, locked_color) == 0xDC, "UiSwitchButtonView.locked_color");
static_assert(offsetof(UiSwitchButtonView, option_key) == 0xF4, "UiSwitchButtonView.option_key");
static_assert(offsetof(UiSwitchButtonView, enabled) == 0xF8, "UiSwitchButtonView.enabled");

struct UiSliderView {
    UiElementView element;
    void *game;
    u8 stepped;
    u8 reserved3d[3];
    UiIntVector values;
    u8 dragging;
    u8 reserved4d[3];
    float position;
    int value;
    int value_index;
    unsigned step_count;
    float minimum;
    float maximum;
    float directional_acceleration;
    const void *option_key;
    u8 last_direction;
    u8 reserved71[3];
    void *thumb;
};

struct UiDropdownView {
    u8 reserved00[0xCA];
    u8 expanded;
    u8 reservedcb[5];
    int selected_index;
    int previous_index;
};

struct UiScreenView {
    u8 reserved00[4];
    void *game;
    u8 reserved08[8];
    int width;
    int height;
    void *client;
    UiSharedVector buttons;
    UiSharedVector elements;
    UiSharedVector tabs;
    UiSharedVector components;
    UiSharedVector selectable_components;
    int selected_tab;
    int selectable_selection;
    void *render_context;
    void *font;
    UiShared dragging;
    u8 reserved70[0x94];
    u8 horizontal_navigation;
    u8 reserved105;
    s16 confirm_binding;
    u8 reserved108[2];
    s16 up_binding;
    s16 down_binding;
    s16 left_binding;
    s16 right_binding;
};

struct UiOptionsScreenView {
    u8 reserved00[0xAC];
    int selection_cache;
    u8 reservedb0[0x34];
    u32 title;
    u8 reservede8[0x30];
    u8 patch_notes_visible;
    u8 manual_visible;
    u8 reserved11a[2];
    int category;
    int scroll_offset;
    u8 reserved124[0x1C];
    UiSharedVector category_buttons;
    u8 reserved14c[0x0C];
    UiSharedVector input_rows;
    u8 reserved164[0x0C];
    UiSharedVector audio_rows;
};

struct UiInGamePlayScreenView {
    u8 reserved00[0xB8];
    u32 hud_delay_timer;
    u8 reservedBC[0x10];
    void *pause_button;
    u8 reservedD0[8];
    void *map_sprites[32];
    void *nether_map_sprite;
    u8 reserved15c[0x90];
    int map_sector;
};

struct UiContainerInventoryScreenView {
    u8 reserved00[0x90];
    u8 item_renderer[0x18];
    void *player;
    u8 reservedAC[0x2C];
    u8 navigation_storage[];
};

struct UiGameInventoryView {
    u8 reserved00[0xD4];
    void *inventory_selection;
};

struct UiInventorySelectionView {
    u8 reserved00[0x10C];
    int selected_slot;
};

struct UiInventoryNavigationNodeView {
    u8 reserved00[8];
    UiInventoryNavigationNodeView *up;
    UiInventoryNavigationNodeView *down;
    UiInventoryNavigationNodeView *left;
    UiInventoryNavigationNodeView *right;
};

struct UiContainerView {
    u8 reserved00[0x38];
    UiSharedVector children;
    u8 reserved44[0x38];
    void *scrolling_pane;
    u8 reserved80[0x0E];
    u8 center_rows;
    u8 reserved8f[5];
    int row_gap;
};

struct UiOptionItemChildrenView {
    u8 reserved00[0x38];
    UiSharedVector children;
};

struct UiOptionItemView {
    u8 reserved00[0x38];
    UiSharedVector children;
};

struct UiOptionsRowView {
    u8 reserved00[0x6C];
    u32 localized_label;
};

struct UiWorldSettingsScreenView {
    u8 reserved00[0x94];
    UiShared option_grid;
    UiIntVector row_widths;
    u8 reservedA8[4];
    int max_selection;
    int grid_item_count;
    u8 reservedB4[0x60];
    int game_mode;
    u8 reserved118[0x90];
    UiShared world_name;
    u8 reserved1B0[8];
    int selected_game_mode;
    u8 selected_world_size;
    u8 reserved1bd[7];
    u8 restricted_setting;
    u8 reserved1C5[0x0F];
    UiShared size_choice;
    u8 reserved1dc[8];
    UiShared always_day;
    UiShared seed;
    u8 reserved1F4[4];
    UiShared world_type;
    u8 reserved200[4];
    void *pack_carousel;
    u8 reserved208[0x14];
    u8 template_kind;
    u8 template_active;
    u8 reserved21e[7];
    u8 pack_id;
    u8 reserved226[0x0A];
    UiShared play_button;
    UiShared delete_button;
};

struct UiProgressScreenView {
    u8 reserved00[0xA0];
    void *progress_handler;
    u8 reservedA4[0x2C];
    void *top_progress_widget;
    void *bottom_progress_widget;
    u32 localized_label;
    int top_label_y;
    int bottom_label_y;
    int top_label_x;
    int bottom_label_x;
    int countdown;
    float timer;
};

struct UiScrollBarView {
    UiElementView element;
    u8 reserved38[0xB4];
};

struct UiScrollingPaneView {
    UiElementView element;
    u8 reserved38[0x3C];
    int viewport_height;
    u8 reserved78[0x98];
    float content_offset;
    u8 reserved114[0xD8];
    UiScrollBarView scroll_bar;
};

static_assert(offsetof(UiInGamePlayScreenView, map_sprites) == 0xD8, "ui_ingame_map_sprites_offset");
static_assert(offsetof(UiInGamePlayScreenView, nether_map_sprite) == 0x158, "ui_ingame_nether_map_sprite_offset");
static_assert(offsetof(UiInGamePlayScreenView, map_sector) == 0x1EC, "ui_ingame_map_sector_offset");
static_assert(offsetof(UiContainerInventoryScreenView, player) == 0xA8, "ui_inventory_player_offset");
static_assert(offsetof(UiContainerInventoryScreenView, navigation_storage) == 0xD8, "ui_inventory_navigation_offset");
static_assert(offsetof(UiGameInventoryView, inventory_selection) == 0xD4, "ui_game_inventory_selection_offset");
static_assert(offsetof(UiInventorySelectionView, selected_slot) == 0x10C, "ui_inventory_selected_slot_offset");
static_assert(offsetof(UiInventoryNavigationNodeView, up) == 0x08, "ui_inventory_node_up_offset");
static_assert(offsetof(UiInventoryNavigationNodeView, down) == 0x0C, "ui_inventory_node_down_offset");
static_assert(offsetof(UiInventoryNavigationNodeView, left) == 0x10, "ui_inventory_node_left_offset");
static_assert(offsetof(UiInventoryNavigationNodeView, right) == 0x14, "ui_inventory_node_right_offset");

static_assert(offsetof(UiElementView, active) == 0x08, "ui_element_active_offset");
static_assert(offsetof(UiElementView, screen_mask) == 0x34, "ui_element_mask_offset");
static_assert(offsetof(UiButtonView, label) == 0x70, "ui_button_label_offset");
static_assert(offsetof(UiElementView, selected) == 0x30, "ui_element_selected_offset");
static_assert(offsetof(UiButtonView, id) == 0x78, "ui_button_id_offset");
static_assert(offsetof(UiButtonView, owner) == 0x84, "ui_button_owner_offset");
static_assert(offsetof(UiButtonView, cached_label_width) == 0x88, "ui_button_width_offset");
static_assert(offsetof(UiButtonView, drop_shadow) == 0x80, "ui_button_drop_shadow_offset");
static_assert(offsetof(UiButtonView, normal_label) == 0x3C, "ui_button_normal_label_offset");
static_assert(offsetof(UiButtonView, pressed_label) == 0x4C, "ui_button_pressed_label_offset");
static_assert(offsetof(UiButtonView, inactive_label) == 0x5C, "ui_button_inactive_label_offset");
static_assert(offsetof(UiButtonView, normal_background) == 0x98, "ui_button_normal_background_offset");
static_assert(offsetof(UiNinePatchLayerView, texture) == 0x78, "ui_nine_patch_texture_offset");
static_assert(offsetof(UiNinePatchLayerView, hidden_quads) == 0x98, "ui_nine_patch_mask_offset");
static_assert(offsetof(UiNinePatchLayerView, quads) == 0x9C, "ui_nine_patch_quads_offset");
static_assert(offsetof(UiSliderView, game) == 0x38, "ui_slider_game_offset");
static_assert(offsetof(UiSliderView, stepped) == 0x3C, "ui_slider_stepped_offset");
static_assert(offsetof(UiSliderView, values) == 0x40, "ui_slider_values_offset");
static_assert(offsetof(UiSliderView, dragging) == 0x4C, "ui_slider_dragging_offset");
static_assert(offsetof(UiSliderView, value) == 0x54, "ui_slider_value_offset");
static_assert(offsetof(UiSliderView, value_index) == 0x58, "ui_slider_value_index_offset");
static_assert(offsetof(UiSliderView, step_count) == 0x5C, "ui_slider_step_count_offset");
static_assert(offsetof(UiSliderView, maximum) == 0x64, "ui_slider_maximum_offset");
static_assert(offsetof(UiSliderView, directional_acceleration) == 0x68, "ui_slider_directional_acceleration_offset");
static_assert(offsetof(UiSliderView, option_key) == 0x6C, "ui_slider_option_key_offset");
static_assert(offsetof(UiSliderView, last_direction) == 0x70, "ui_slider_last_direction_offset");
static_assert(offsetof(UiSliderView, thumb) == 0x74, "ui_slider_thumb_offset");
static_assert(sizeof(UiSliderView) == 0x78, "ui_slider_size");
static_assert(offsetof(UiDropdownView, expanded) == 0xCA, "ui_dropdown_expanded_offset");
static_assert(offsetof(UiDropdownView, selected_index) == 0xD0, "ui_dropdown_selected_offset");
static_assert(offsetof(UiDropdownView, previous_index) == 0xD4, "ui_dropdown_previous_offset");
static_assert(offsetof(UiSliderView, position) == 0x50, "ui_slider_position_offset");
static_assert(offsetof(UiSliderView, minimum) == 0x60, "ui_slider_minimum_offset");
static_assert(offsetof(UiScreenView, buttons) == 0x1C, "ui_screen_buttons_offset");
static_assert(offsetof(UiScreenView, tabs) == 0x34, "ui_screen_tabs_offset");
static_assert(offsetof(UiScreenView, game) == 0x4, "ui_screen_game_offset");
static_assert(offsetof(UiScreenView, client) == 0x18, "ui_screen_client_offset");
static_assert(offsetof(UiScreenView, components) == 0x40, "ui_screen_components_offset");
static_assert(offsetof(UiScreenView, selectable_components) == 0x4C, "ui_screen_selectables_offset");
static_assert(offsetof(UiScreenView, selected_tab) == 0x58, "ui_screen_selected_tab_offset");
static_assert(offsetof(UiScreenView, selectable_selection) == 0x5C, "ui_screen_selectable_selection_offset");
static_assert(offsetof(UiScreenView, render_context) == 0x60, "ui_screen_render_context_offset");
static_assert(offsetof(UiScreenView, font) == 0x64, "ui_screen_font_offset");
static_assert(offsetof(UiInGamePlayScreenView, hud_delay_timer) == 0xB8, "ui_ingame_hud_delay_offset");
static_assert(offsetof(UiInGamePlayScreenView, pause_button) == 0xCC, "ui_ingame_pause_offset");
static_assert(offsetof(UiContainerView, children) == 0x38, "ui_container_children_offset");
static_assert(offsetof(UiOptionItemChildrenView, children) == 0x38, "ui_option_item_children_offset");
static_assert(offsetof(UiOptionsRowView, localized_label) == 0x6C, "ui_options_row_label_offset");
static_assert(offsetof(UiWorldSettingsScreenView, option_grid) == 0x94, "ui_world_grid_offset");
static_assert(offsetof(UiWorldSettingsScreenView, row_widths) == 0x9C, "ui_world_rows_offset");
static_assert(offsetof(UiWorldSettingsScreenView, game_mode) == 0x114, "ui_world_mode_offset");
static_assert(offsetof(UiWorldSettingsScreenView, selected_game_mode) == 0x1B8, "ui_world_selected_mode_offset");
static_assert(offsetof(UiWorldSettingsScreenView, world_name) == 0x1A8, "ui_world_name_offset");
static_assert(offsetof(UiWorldSettingsScreenView, seed) == 0x1EC, "ui_world_seed_offset");
static_assert(offsetof(UiWorldSettingsScreenView, always_day) == 0x1E4, "ui_world_always_day_offset");
static_assert(offsetof(UiWorldSettingsScreenView, world_type) == 0x1F8, "ui_world_type_offset");
static_assert(offsetof(UiProgressScreenView, progress_handler) == 0xA0, "ui_progress_handler_offset");
static_assert(offsetof(UiProgressScreenView, top_progress_widget) == 0xD0, "ui_progress_top_widget_offset");
static_assert(offsetof(UiProgressScreenView, localized_label) == 0xD8, "ui_progress_label_offset");
static_assert(offsetof(UiProgressScreenView, countdown) == 0xEC, "ui_progress_countdown_offset");
static_assert(offsetof(UiProgressScreenView, timer) == 0xF0, "ui_progress_timer_offset");
static_assert(offsetof(UiScrollingPaneView, viewport_height) == 0x74, "ui_pane_viewport_height_offset");
static_assert(offsetof(UiScrollingPaneView, content_offset) == 0x110, "ui_pane_content_offset_offset");
static_assert(offsetof(UiScrollingPaneView, scroll_bar) == 0x1EC, "ui_pane_scroll_bar_offset");
static_assert(sizeof(UiScrollingPaneView) == 0x2D8, "ui_pane_size");
static_assert(sizeof(UiScrollBarView) == 0xEC, "ui_scroll_bar_size");

static_assert(offsetof(UiScreenView, confirm_binding) == 0x106, "uiscreenview_confirm_binding_offset");
static_assert(offsetof(UiScreenView, up_binding) == 0x10A, "uiscreenview_up_binding_offset");
static_assert(offsetof(UiScreenView, down_binding) == 0x10C, "uiscreenview_down_binding_offset");
static_assert(offsetof(UiOptionsScreenView, selection_cache) == 0xAC, "uioptionsscreenview_selection_cache_offset");
static_assert(offsetof(UiOptionsScreenView, title) == 0xE4, "uioptionsscreenview_title_offset");
static_assert(offsetof(UiOptionsScreenView, patch_notes_visible) == 0x118,
              "uioptionsscreenview_patch_notes_visible_offset");
static_assert(offsetof(UiOptionsScreenView, manual_visible) == 0x119, "uioptionsscreenview_manual_visible_offset");
static_assert(offsetof(UiOptionsScreenView, category) == 0x11C, "uioptionsscreenview_category_offset");
static_assert(offsetof(UiOptionsScreenView, scroll_offset) == 0x120, "uioptionsscreenview_scroll_offset_offset");
static_assert(offsetof(UiOptionsScreenView, category_buttons) == 0x140, "uioptionsscreenview_category_buttons_offset");
static_assert(offsetof(UiOptionsScreenView, input_rows) == 0x158, "uioptionsscreenview_input_rows_offset");
static_assert(offsetof(UiOptionsScreenView, audio_rows) == 0x170, "uioptionsscreenview_audio_rows_offset");
static_assert(offsetof(UiWorldSettingsScreenView, selected_world_size) == 0x1BC,
              "uiworldsettingsscreenview_selected_world_size_offset");
static_assert(offsetof(UiWorldSettingsScreenView, size_choice) == 0x1D4,
              "uiworldsettingsscreenview_size_choice_offset");
static_assert(offsetof(UiWorldSettingsScreenView, pack_carousel) == 0x204,
              "uiworldsettingsscreenview_pack_carousel_offset");
static_assert(offsetof(UiWorldSettingsScreenView, template_kind) == 0x21C,
              "uiworldsettingsscreenview_template_kind_offset");
static_assert(offsetof(UiWorldSettingsScreenView, template_active) == 0x21D,
              "uiworldsettingsscreenview_template_active_offset");
static_assert(offsetof(UiWorldSettingsScreenView, pack_id) == 0x225, "uiworldsettingsscreenview_pack_id_offset");
static_assert(offsetof(UiWorldSettingsScreenView, play_button) == 0x230,
              "uiworldsettingsscreenview_play_button_offset");
static_assert(offsetof(UiWorldSettingsScreenView, delete_button) == 0x238,
              "uiworldsettingsscreenview_delete_button_offset");

struct UiGridScreenView {
    u8 reserved00[0x94];
    UiShared container;
    UiIntVector row_widths;
    int selected_child;
    u8 reservedac[0x8];
    u8 active;
    u8 reservedb5[0x3];
    int selected_row;
    int selected_column;
};

static_assert(offsetof(UiGridScreenView, container) == 0x94, "UiGridScreenView.container");
static_assert(offsetof(UiGridScreenView, row_widths) == 0x9C, "UiGridScreenView.row_widths");
static_assert(offsetof(UiGridScreenView, selected_child) == 0xA8, "UiGridScreenView.selected_child");
static_assert(offsetof(UiGridScreenView, active) == 0xB4, "UiGridScreenView.active");
static_assert(offsetof(UiGridScreenView, selected_row) == 0xB8, "UiGridScreenView.selected_row");
static_assert(offsetof(UiGridScreenView, selected_column) == 0xBC, "UiGridScreenView.selected_column");

struct UiTextInputView {
    u8 reserved00[0x38];
    u32 text;
    void *listener;
    u8 reserved40[0x18];
    int id;
    u8 reserved5c[0x4];
    unsigned limit;
};

static_assert(offsetof(UiTextInputView, text) == 0x38, "UiTextInputView.text");
static_assert(offsetof(UiTextInputView, listener) == 0x3C, "UiTextInputView.listener");
static_assert(offsetof(UiTextInputView, id) == 0x58, "UiTextInputView.id");
static_assert(offsetof(UiTextInputView, limit) == 0x60, "UiTextInputView.limit");

struct UiTextLabelView {
    u8 reserved00[0x44];
    Color color;
    int text_x;
    int text_y;
};

static_assert(offsetof(UiTextLabelView, text_x) == 0x54, "UiTextLabelView.text_x");
static_assert(offsetof(UiTextLabelView, text_y) == 0x58, "UiTextLabelView.text_y");
static_assert(offsetof(UiTextLabelView, color) == 0x44, "UiTextLabelView.color");

struct UiAnvilScreenView {
    u8 reserved00[0x198];
    UiShared name;
};

static_assert(offsetof(UiAnvilScreenView, name) == 0x198, "UiAnvilScreenView.name");

struct UiScreenTitleView {
    u8 reserved00[0xE0];
    u32 title;
};

static_assert(offsetof(UiScreenTitleView, title) == 0xE0, "UiScreenTitleView.title");

struct UiServerRowView {
    u8 reserved00[0xA4];
    void *thumbnail;
    u8 reserveda8[8];
    u32 title;
    u32 message;
    int players;
    int capacity;
};

static_assert(offsetof(UiServerRowView, thumbnail) == 0xA4, "UiServerRowView.thumbnail");
static_assert(offsetof(UiServerRowView, title) == 0xB0, "UiServerRowView.title");
static_assert(offsetof(UiServerRowView, message) == 0xB4, "UiServerRowView.message");
static_assert(offsetof(UiServerRowView, players) == 0xB8, "UiServerRowView.players");
static_assert(offsetof(UiServerRowView, capacity) == 0xBC, "UiServerRowView.capacity");

struct UiPatchNotesScreenView {
    u8 reserved00[0xA0];
    int content_width;
    int content_y;
};

static_assert(offsetof(UiPatchNotesScreenView, content_width) == 0xA0, "UiPatchNotesScreenView.content_width");
static_assert(offsetof(UiPatchNotesScreenView, content_y) == 0xA4, "UiPatchNotesScreenView.content_y");

struct UiWorldCardView {
    u8 reserved00[0xA4];
    void *sprite;
};

static_assert(offsetof(UiWorldCardView, sprite) == 0xA4, "UiWorldCardView.sprite");

static_assert(offsetof(UiScreenView, horizontal_navigation) == 0x104, "UiScreenView.horizontal_navigation");
static_assert(offsetof(UiScreenView, left_binding) == 0x10E, "UiScreenView.left_binding");
static_assert(offsetof(UiScreenView, right_binding) == 0x110, "UiScreenView.right_binding");
static_assert(offsetof(UiContainerView, scrolling_pane) == 0x7C, "UiContainerView.scrolling_pane");
static_assert(offsetof(UiContainerView, center_rows) == 0x8E, "UiContainerView.center_rows");
static_assert(offsetof(UiContainerView, row_gap) == 0x94, "UiContainerView.row_gap");

struct UiIconButtonView {
    u8 reserved00[0xA4];
    void *icon_sprite;
};
static_assert(offsetof(UiIconButtonView, icon_sprite) == 0xA4, "UiIconButtonView.icon_sprite");
static_assert(offsetof(UiScreenView, width) == 0x10, "UiScreenView.width");
static_assert(offsetof(UiScreenView, height) == 0x14, "UiScreenView.height");

#endif
