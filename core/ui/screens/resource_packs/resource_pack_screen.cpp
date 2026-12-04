#include "resource_pack_screen.h"
#include "ui_form_screen.h"
#include "ui_warning_dialog.h"
#include "ui_localize.h"
#include "ui_runtime.h"
#include "ui_file_size.h"
#include "ui_control_metrics.h"
#include "resourcepack/world_pack_service.h"
#include "resourcepack/global_resources.h"
#include "resourcepack/behavior_pack_service.h"
#include "state.h"

enum {
    PACK_ROW_BASE = 10000,
    PACK_ADD = 9000,
    PACK_REMOVE,
    PACK_UP,
    PACK_DOWN,
    PACK_ACTION_HEIGHT = UI_SETTINGS_BUTTON_HEIGHT,
    PACK_ACTION_FOOTER = PACK_ACTION_HEIGHT + UI_REFERENCE_TEXT_INSET,
    PACK_ACTION_STEP = PACK_ACTION_HEIGHT + 3
};
static const UiFormCardOptions pack_card_options = {.collapsed_description_lines = 2,
                                                    .fallback_icon = "resourcepacks/vanilla/client/pack_icon.png",
                                                    .fallback_resource_type = 1,
                                                    .fallback_source_width = 64,
                                                    .fallback_source_height = 64,
                                                    .title_mode = UI_FORM_CARD_TITLE_MARQUEE};
struct PackScreen {
    void *parent;
    int global;
    int behavior;
    int warned;
    int pending_action;
    int readonly;
    WorldPackSelection global_selection;
    UiForm *form;
    WorldPackSelection *selection;
    PackIdentity selected;
    PackIdentity rows[PACK_CATALOGUE_LIMIT];
    u32 row_count;
    int expanded;
    int selected_active;
    int action_focus;
    UiWarningDialog *prompt;
};

static void populate(PackScreen *state);
static void pressed(UiForm *form, void *context, int id);

static void warning_reply(void *context, UiWarningDialogChoice choice) {
    PackScreen *state = static_cast<PackScreen *>(context);
    state->prompt = nullptr;
    if (choice == UI_WARNING_YES) {
        state->warned = 1;
        pressed(state->form, state, state->pending_action);
    }
}

static void error(UiForm *form, const char *key) {
    char text[256];
    ui_localized_label(text, sizeof(text), key, key);
    ui_form_set_error(form, text);
}

static int same(const PackIdentity *a, const PackIdentity *b) {
    return streq(a->uuid, b->uuid) && streq(a->version, b->version);
}

static void missing_reply(void *context, UiWarningDialogChoice choice) {
    PackScreen *state = static_cast<PackScreen *>(context);
    state->prompt = nullptr;
    if (choice == UI_WARNING_YES) {
        world_pack_selection_add(state->selection, &state->selected);
        state->selected_active = 1;
        populate(state);
    }
}

static void notice_reply(void *context, UiWarningDialogChoice) {
    (static_cast<PackScreen *>(context))->prompt = nullptr;
}

static void pressed(UiForm *form, void *context, int id) {
    PackScreen *state = static_cast<PackScreen *>(context);
    if (id >= PACK_ROW_BASE) {
        u32 index = id - PACK_ROW_BASE;
        if (index >= state->row_count) {
            return;
        }
        int was_selected = state->expanded && same(&state->selected, &state->rows[index]);
        state->selected = state->rows[index];
        state->expanded = !was_selected;
        state->action_focus = 0;
        state->selected_active = world_pack_selection_index(state->selection, &state->selected) >= 0;
        if (!state->selected_active) {
            void *stack = world_pack_selection_stack(state->selection, nullptr);
            const WorldPackStackEntry *entries;
            u32 count = world_pack_stack_entries(stack, &entries);
            const PackCatalogueEntry *selected = pack_catalogue_find(&state->selected);
            for (u32 i = 0; selected && i < count; i++) {
                if (entries[i].pack == selected->pack) {
                    state->selected_active = 1;
                }
            }
            (reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy))(&stack);
        }
    } else {
        if (state->readonly) {
            return;
        }
        state->action_focus = id;
        if (state->behavior && !state->warned && behavior_pack_service_editing_world() &&
            (id == PACK_ADD || id == PACK_REMOVE)) {
            state->pending_action = id;
            state->prompt =
                ui_warning_dialog_open(ui_form_screen(form), "resourcePack.warning.body", "", warning_reply, state);
            return;
        }
        const PackCatalogueEntry *selected = pack_catalogue_find(&state->selected);
        if (id == PACK_ADD) {
            if (!selected) {
                return;
            }
            if (world_pack_missing_dependencies(selected->pack)) {
                state->prompt = ui_warning_dialog_open(ui_form_screen(form), "resourcePack.missingDependency.body", "",
                                                       missing_reply, state);
                return;
            }
            if (!world_pack_selection_add(state->selection, &state->selected)) {
                return;
            }
            state->selected_active = 1;
        } else if (id == PACK_REMOVE) {
            if (selected && world_pack_selection_required_by(state->selection, selected->pack)) {
                state->prompt = ui_warning_dialog_open(ui_form_screen(form), "resourcePack.requiredDependency.body", "",
                                                       notice_reply, state);
                return;
            }
            world_pack_selection_remove(state->selection, &state->selected);
            state->selected_active = 0;
        } else if (id == PACK_UP || id == PACK_DOWN) {
            world_pack_selection_move(state->selection, &state->selected, id == PACK_UP ? -1 : 1);
        }
    }
    populate(state);
}

static void controls(PackScreen *state, int active, int card) {
    UiForm *form = state->form;
    UiFormCardOptions options = pack_card_options;
    options.footer_height = PACK_ACTION_FOOTER;
    ui_form_set_card_options(form, card, &options);
    int id = ui_form_button_icon(form, "", active ? PACK_REMOVE : PACK_ADD, pressed,
                                 active ? "resourcepacks/vanilla/client/textures/numc3ds/pack_minus.png"
                                        : "resourcepacks/vanilla/client/textures/numc3ds/pack_plus.png",
                                 0, active ? 6 : 0, 11, active ? 3 : 11, 11, active ? 3 : 11, 0);
    ui_form_set_icon_resource_type(form, id, 1);
    ui_form_anchor_control(
        form, id, card,
        UiRect{UI_REFERENCE_CARD_TEXT_INSET, -PACK_ACTION_FOOTER, PACK_ACTION_HEIGHT, PACK_ACTION_HEIGHT});
    int primary = id;
    ui_form_set_navigation_links(form, card, -1, primary, -1, primary);
    ui_form_set_navigation_links(form, primary, card, -1, card, active ? PACK_UP : -1);
    if (active) {
        int index = world_pack_selection_index(state->selection, &state->selected);
        id = ui_form_button_icon(form, "", PACK_UP, pressed,
                                 "resourcepacks/vanilla/client/textures/numc3ds/pack_up.png", 0, 0, 11, 9, 11, 9, 0);
        ui_form_set_icon_resource_type(form, id, 1);
        ui_form_anchor_control(
            form, id, card,
            UiRect{static_cast<int>(UI_REFERENCE_CARD_TEXT_INSET) + static_cast<int>(PACK_ACTION_STEP),
                   -PACK_ACTION_FOOTER, PACK_ACTION_HEIGHT, PACK_ACTION_HEIGHT});
        ui_form_set_enabled(form, id, index > 0);
        ui_form_set_navigation_links(form, id, card, -1, primary, PACK_DOWN);
        id = ui_form_button_icon(form, "", PACK_DOWN, pressed,
                                 "resourcepacks/vanilla/client/textures/numc3ds/pack_down.png", 0, 1, 11, 9, 11, 9, 0);
        ui_form_set_icon_resource_type(form, id, 1);
        ui_form_anchor_control(form, id, card,
                               UiRect{UI_REFERENCE_CARD_TEXT_INSET + PACK_ACTION_STEP * 2, -PACK_ACTION_FOOTER,
                                      PACK_ACTION_HEIGHT, PACK_ACTION_HEIGHT});
        ui_form_set_enabled(form, id, index >= 0 && static_cast<u32>(index + 1) < state->selection->count);
        ui_form_set_navigation_links(form, id, card, -1, PACK_UP, -1);
    }
}

static void row(PackScreen *state, const PackIdentity *identity, int active) {
    if (state->row_count == PACK_CATALOGUE_LIMIT) {
        return;
    }
    const PackCatalogueEntry *entry = pack_catalogue_find(identity);
    u32 index = state->row_count++;
    state->rows[index] = *identity;
    int id =
        ui_form_card(state->form, entry ? entry->name : identity->uuid,
                     entry ? entry->description : "resourcePack.invalid.description", entry ? entry->icon : nullptr,
                     entry ? entry->icon_width : 64, entry ? entry->icon_height : 64, PACK_ROW_BASE + index, pressed);
    ui_form_set_card_options(state->form, id, &pack_card_options);
    char size[32];
    ui_file_size(size, sizeof(size), entry ? entry->bytes : 0);
    ui_form_set_trailing_text(state->form, id, size);
    if (same(&state->selected, identity)) {
        int focus = PACK_ROW_BASE + index;
        if (state->expanded) {
            ui_form_set_card_expanded(state->form, id, 1);
            if (!state->readonly) {
                controls(state, active, id);
            }
            int selected = world_pack_selection_index(state->selection, identity);
            if (state->action_focus == PACK_UP && selected > 0) {
                focus = PACK_UP;
            } else if (state->action_focus == PACK_DOWN && selected >= 0 &&
                       static_cast<u32>(selected + 1) < state->selection->count) {
                focus = PACK_DOWN;
            } else if (state->action_focus == PACK_ADD || state->action_focus == PACK_REMOVE) {
                focus = active ? PACK_REMOVE : PACK_ADD;
            }
        }
        ui_form_set_focus(state->form, focus);
    }
}

static void populate(PackScreen *state) {
    UiForm *form = state->form;
    ui_form_clear_fields(form);
    if (state->readonly) {
        ui_form_paragraph(form, "resourcePack.error.ingame.packs");
    }
    state->row_count = 0;
    if (state->behavior) {
        ui_form_paragraph(form, "resourcePack.header.behavior");
    } else if (!state->global) {
        ui_form_checkbox(form, "resourcePack.header.level", &state->selection->required);
    }
    int header = ui_form_label(
        form, state->behavior ? "resourcePack.selected.title.behaviorPacks" : "resourcePack.selected.title.packs");
    void *stack = world_pack_selection_stack(state->selection, nullptr);
    const WorldPackStackEntry *active;
    u32 count = world_pack_stack_entries(stack, &active);
    u64 bytes = 0;
    for (u32 i = 0; i < count; i++) {
        const PackCatalogueEntry *entry = pack_catalogue_pack(active[i].pack);
        if (entry) {
            bytes += entry->bytes;
            row(state, &entry->identity, 1);
        }
    }
    char size[32];
    ui_file_size(size, sizeof(size), bytes);
    ui_form_set_trailing_text(form, header, size);
    for (u32 i = 0; i < state->selection->count; i++) {
        if (!pack_catalogue_find(&state->selection->packs[i])) {
            row(state, &state->selection->packs[i], 1);
        }
    }
    if (state->behavior) {
        int base = ui_form_card(form, "resourcePack.vanilla.name", "resourcePack.description.default.behaviorPacks",
                                "resourcepacks/vanilla/client/pack_icon.png", 64, 64, 0, nullptr);
        ui_form_set_card_options(form, base, &pack_card_options);
        ui_form_set_enabled(form, base, 0);
    } else if (state->global) {
        int base = ui_form_card(form, "resourcePack.vanilla.name", "resourcePack.vanilla.description",
                                "resourcepacks/vanilla/client/pack_icon.png", 64, 64, 0, nullptr);
        ui_form_set_card_options(form, base, &pack_card_options);
        ui_form_set_enabled(form, base, 0);
    } else {
        int global = ui_form_card(form, "menu.globalpacks", "resourcePack.description.default.level",
                                  "resourcepacks/vanilla/client/pack_icon.png", 64, 64, 0, nullptr);
        ui_form_set_card_options(form, global, &pack_card_options);
        ui_form_set_enabled(form, global, 0);
    }
    ui_form_spacer(form, 6);
    ui_form_label(
        form, state->behavior ? "resourcePack.available.title.behaviorPacks" : "resourcePack.available.title.packs");
    for (u32 i = 0; i < pack_catalogue_count(); i++) {
        const PackCatalogueEntry *entry = pack_catalogue_get(i);
        u32 types = state->behavior ? PACK_MODULE_DATA : PACK_MODULE_RESOURCES;
        if (!(entry->modules & types) || pack_catalogue_find(&entry->identity) != entry ||
            ((state->global || state->behavior) && entry->base)) {
            continue;
        }
        int selected = 0;
        for (u32 j = 0; j < count; j++) {
            const PackCatalogueEntry *applied = pack_catalogue_pack(active[j].pack);
            if (applied && same(&applied->identity, &entry->identity)) {
                selected = 1;
            }
        }
        if (!selected) {
            row(state, &entry->identity, 0);
        }
    }
    (reinterpret_cast<void (*)(void **)>(SEAM_ResourcePackStackOwnedPointer_destroy))(&stack);
    ui_form_spacer(form, 10);
    const char *description = "resourcePack.description.bottom.level";
    if (state->behavior) {
        description = "resourcePack.description.bottom.behaviorPacks";
    } else if (state->global) {
        description = "resourcePack.description.bottom.global";
    }
    ui_form_paragraph(form, description);
    ui_form_rebuild(form);
}

static int back(UiForm *form, void *context) {
    PackScreen *state = static_cast<PackScreen *>(context);
    int saved;
    if (state->behavior) {
        saved = behavior_pack_service_commit();
    } else if (state->global) {
        saved = global_resources_commit(ui_screen_game(state->parent), state->selection);
    } else {
        saved = world_pack_service_commit(state->parent);
    }
    if (!saved) {
        error(form, "disconnectionScreen.resourcePack");
        return 1;
    }
    return 0;
}

static void closed(UiForm *, void *context) {
    PackScreen *state = static_cast<PackScreen *>(context);
    if (state->prompt) {
        ui_warning_dialog_cancel(state->prompt);
    }
    state->prompt = nullptr;
}

static int show(void *parent, int global, int behavior) {
    const char *title = "menu.resourcepacks";
    if (behavior) {
        title = "menu.behaviors";
    } else if (global) {
        title = "menu.globalpacks";
    }
    UiForm *form = ui_form_create(parent, title);
    if (!form) {
        return 0;
    }
    PackScreen *state = static_cast<PackScreen *>(ui_form_alloc_state(form, sizeof(*state)));
    if (!state) {
        ui_form_destroy(form);
        return 0;
    }
    zero(state, sizeof(*state));
    state->parent = parent;
    state->form = form;
    state->global = global;
    state->behavior = behavior;
    state->readonly = global && *(static_cast<u8 *>(parent) + SEAM_Options_inGameOffset);
    if (behavior) {
        state->selection = behavior_pack_service_selection();
    } else if (global) {
        state->selection = &state->global_selection;
    } else {
        state->selection = world_pack_service_selection();
    }
    if (global && state->selection && !global_resources_edit(ui_screen_game(parent), state->selection)) {
        ui_form_destroy(form);
        return 0;
    }
    if (!state->selection) {
        ui_form_destroy(form);
        return 0;
    }
    ui_form_set_context(form, state);
    UiFormStyle style = ui_form_style_world;
    style.row_spacing = 2;
    style.scrollbar_width = UI_REFERENCE_SCROLLBAR_WIDTH;
    style.scrollbar_gap = UI_REFERENCE_SCROLLBAR_GAP;
    ui_form_set_style(form, &style);
    ui_form_set_on_back(form, back);
    ui_form_set_on_close(form, closed);
    populate(state);
    if (!ui_form_show(form)) {
        ui_form_destroy(form);
        return 0;
    }
    return 1;
}

int resource_pack_screen_show(void *parent) {
    return show(parent, 0, 0);
}
int resource_pack_screen_show_global(void *parent) {
    return show(parent, 1, 0);
}

int resource_pack_screen_show_behavior(void *parent) {
    return show(parent, 0, 1);
}
