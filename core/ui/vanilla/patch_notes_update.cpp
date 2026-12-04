#include "patch_notes_update.h"
#include "patch_notes_update_progress.h"
#include "progress_screen_ui.h"
#include "update_restart_popup.h"
#include "../../update/update_manifest.h"
#include "../../update/update_service.h"
#include "game_views.h"
#include "hook_manager.h"
#include "ui_controller_tips.h"
#include "ui_heap.h"
#include "ui_input.h"
#include "ui_localize.h"
#include "ui_native_vtable.h"
#include "ui_screen_vtables.h"
#include "ui_seam_bridge.h"
#include "ui_warning_dialog.h"

namespace {
constexpr u32 patch_notes_vtable_bytes = 107 * sizeof(u32);
constexpr unsigned render_button_tips_slot = 103;
constexpr int check_glyph = 2;
constexpr unsigned note_line_limit = 240;
constexpr char escaped_pipe = '\x1f';

constinit NuMC3DS_Hook setup_hook{};
constinit UiNativeVtable vtable{};
constinit UiMenuBindings bindings{};
constinit int check_binding{-1};
constinit void *preview{};
constinit bool preview_pending{};
constinit bool parsing_preview{};
constinit bool warning_open{};
constinit bool restart_requested{};

template <typename Fn> Fn original(unsigned slot) {
    return reinterpret_cast<Fn>(static_cast<const u32 *>(vtable.source_entries)[slot]);
}

void close_preview(void *screen) {
    if (screen == preview) {
        preview = nullptr;
        ui_screen_close(screen);
    }
}

void mapped(void *screen, int button, int event) {
    const auto state = update_state();
    if (state == UpdateState::Idle && button >= 0 && button == check_binding) {
        ui_play_button_sound(screen);
        if (patch_notes_update_progress_open(ui_screen_game(screen), false)) {
            update_check();
        }
        return;
    }
    if (state == UpdateState::Available && screen == preview && button >= 0) {
        if (button == bindings.ok) {
            ui_play_button_sound(screen);
            if (patch_notes_update_progress_open(ui_screen_game(screen), true)) {
                update_accept();
            }
            return;
        }
        if (button == bindings.cancel) {
            update_dismiss();
            if (update_state() == UpdateState::Idle) {
                close_preview(screen);
            }
            return;
        }
    }
    if (state == UpdateState::Idle || (state == UpdateState::Available && screen == preview)) {
        original<void (*)(void *, int, int)>(SCREEN_VTBL_HANDLE_MAPPED)(screen, button, event);
    }
}

void mapped_down(void *screen, int button, int event) {
    const auto state = update_state();
    if ((state == UpdateState::Idle && button != check_binding) ||
        (state == UpdateState::Available && screen == preview && button != bindings.ok && button != bindings.cancel)) {
        original<void (*)(void *, int, int)>(SCREEN_VTBL_HANDLE_MAPPED_DOWN)(screen, button, event);
    }
}

int back(void *screen, int reason) {
    if (update_state() == UpdateState::Idle) {
        return original<int (*)(void *, int)>(SCREEN_VTBL_ON_BACK)(screen, reason);
    }
    if (update_state() == UpdateState::Available && screen == preview && reason == 0) {
        update_dismiss();
        if (update_state() == UpdateState::Idle) {
            close_preview(screen);
        }
    }
    return 1;
}

template <unsigned Slot> void touch(void *screen, int x, int y) {
    const auto state = update_state();
    if (state == UpdateState::Idle || (state == UpdateState::Available && screen == preview)) {
        original<void (*)(void *, int, int)>(Slot)(screen, x, y);
    }
}

void render_button_tips(void *screen, int show_select, int show_back) {
    const auto state = update_state();
    if (state == UpdateState::Idle && check_binding >= 0) {
        const UiControllerTip tips[] = {
            {check_glyph, "numc3ds.update.check"},
            {UI_CONTROLLER_BUTTON_BACK, "gui.back"},
        };
        if (ui_controller_tips_render(screen, tips, 2)) {
            return;
        }
    } else if (state == UpdateState::Available && screen == preview) {
        const UiControllerTip tips[] = {
            {UI_CONTROLLER_BUTTON_SELECT, "numc3ds.update.install"},
            {UI_CONTROLLER_BUTTON_BACK, "gui.cancel"},
        };
        ui_controller_tips_render(screen, tips, 2);
        return;
    } else if (state != UpdateState::Idle) {
        ui_controller_tips_render_standard(screen, 0, 0);
        return;
    }
    original<void (*)(void *, int, int)>(render_button_tips_slot)(screen, show_select, show_back);
}

void *entry_text(void *out, void *key, void *arguments) {
    if (!parsing_preview) {
        return reinterpret_cast<LocalizationGetFn>(SEAM_Localization_get)(out, key, arguments);
    }
    const auto *text = *static_cast<const char **>(key);
    char line[note_line_limit + 1];
    copy_text(line, text, note_line_limit);
    for (char *at = line; *at; ++at) {
        if (*at == escaped_pipe) {
            *at = '|';
        }
    }
    ui_seam_string_init(out, line);
    return out;
}

void parse_entries(void *screen, const char *text, u32 length) {
    auto parse = reinterpret_cast<void (*)(void *, const char *, u32)>(SEAM_PatchNotes_parseEntries);
    if (screen != preview) {
        parse(screen, text, length);
        return;
    }
    const char *notes = update_notes();
    char announcement[note_line_limit + 1];
    ui_localized_label(announcement, sizeof(announcement), "numc3ds.update.available", "A new update is available.");
    const u32 announcement_length = text_len(announcement);
    const u32 capacity = 3 * text_len(notes) + announcement_length + 11;
    auto *encoded = static_cast<char *>(ui_heap_alloc(capacity));
    if (!encoded) {
        parse(screen, text, length);
        return;
    }
    char *out = encoded;
    *out++ = '\x1e';
    *out++ = 'f';
    cp(out, announcement, announcement_length);
    out += announcement_length;
    *out++ = '\x1e';
    *out++ = 'r';
    *out++ = '|';
    *out++ = '\n';
    *out++ = '|';
    *out++ = '\n';
    unsigned column = 0;
    for (const char *at = notes; *at; ++at) {
        const char ch = *at;
        if (ch == '\n' || (column >= note_line_limit - 3 && (static_cast<u8>(ch) & 0xC0) != 0x80)) {
            *out++ = '|';
            *out++ = '\n';
            column = 0;
            if (ch == '\n') {
                continue;
            }
        }
        *out++ = ch == '|' ? escaped_pipe : ch;
        ++column;
    }
    *out++ = '|';
    *out = 0;
    parsing_preview = true;
    parse(screen, encoded, out - encoded);
    parsing_preview = false;
    ui_heap_free(encoded);
}

void setup(void *screen) {
    if (preview_pending) {
        preview = screen;
        preview_pending = false;
    }
    reinterpret_cast<void (*)(void *)>(setup_hook.trampoline)(screen);
    if (!vtable.entries) {
        if (!ui_native_vtable_clone(&vtable, *static_cast<void **>(screen), patch_notes_vtable_bytes, 8)) {
            return;
        }
        const struct {
            unsigned slot;
            void *handler;
        } hooks[] = {
            {SCREEN_VTBL_ON_BACK, reinterpret_cast<void *>(back)},
            {SCREEN_VTBL_HANDLE_MAPPED, reinterpret_cast<void *>(mapped)},
            {SCREEN_VTBL_HANDLE_MAPPED_DOWN, reinterpret_cast<void *>(mapped_down)},
            {SCREEN_VTBL_TOUCH_DOWN, reinterpret_cast<void *>(touch<SCREEN_VTBL_TOUCH_DOWN>)},
            {SCREEN_VTBL_TOUCH_RELEASE, reinterpret_cast<void *>(touch<SCREEN_VTBL_TOUCH_RELEASE>)},
            {render_button_tips_slot, reinterpret_cast<void *>(render_button_tips)},
        };
        for (const auto &hook : hooks) {
            if (!ui_native_vtable_patch(&vtable, hook.slot, hook.handler, nullptr)) {
                ui_native_vtable_destroy(&vtable);
                return;
            }
        }
    }
    if (*static_cast<void **>(screen) == vtable.source_entries) {
        ui_native_vtable_apply(screen, 0, &vtable);
    }
    bindings = ui_resolve_input_bindings(screen);
    check_binding = ui_input_binding(screen, "button.controller_select");
}

void close_warning(void *screen, UiWarningDialogChoice) {
    warning_open = false;
    update_dismiss();
    close_preview(screen);
}
}

void patch_notes_update_render(void *screen, unsigned flags) {
    if (!(flags & UI_SCREEN_TOP) || progress_screen_ui_current_screen()) {
        return;
    }
    const auto state = update_state();
    if (state == UpdateState::Available && !preview && !preview_pending) {
        auto *chooser = static_cast<MinecraftGameView *>(ui_screen_game(screen))->screen_chooser;
        preview_pending = true;
        reinterpret_cast<void (*)(void *)>(SEAM_ScreenChooser_openPatchNotesScreen)(chooser);
    } else if (state == UpdateState::Restart && !restart_requested) {
        restart_requested = true;
        update_restart_popup_open(static_cast<MinecraftGameView *>(ui_screen_game(screen))->screen_chooser);
    } else if (!warning_open) {
        if (state == UpdateState::Current) {
            warning_open = ui_warning_dialog_open_ok(screen, "numc3ds.update.current", "NuMC3DS is up to date.",
                                                    close_warning, screen) != nullptr;
        } else if (state == UpdateState::Error) {
            warning_open = ui_warning_dialog_open_ok(screen, nullptr, update_error(), close_warning, screen) != nullptr;
        } else if (state == UpdateState::Recovery) {
            warning_open = ui_warning_dialog_open_ok(screen, "numc3ds.update.recovery",
                "The old files could not be restored. Backups are in luma/.numc3ds-update.", close_warning, screen) != nullptr;
        }
    }
}

int patch_notes_update_install() {
    int result = hook_install_pair(&setup_hook, SEAM_PatchNotesScreen_setup, setup, 0xE92D4FF0u, 0xE1A04000u);
    if (!result) {
        result = hook_manager_patch_call(SEAM_PatchNotes_parseEntriesCall, 0xEBFFFDE4u,
                                         reinterpret_cast<u32>(parse_entries));
    }
    if (!result) {
        result = hook_manager_patch_call(SEAM_PatchNotes_entryLocalizationCall, 0xEBF91D6Cu,
                                         reinterpret_cast<u32>(entry_text));
    }
    return result ? result : update_restart_popup_install();
}
