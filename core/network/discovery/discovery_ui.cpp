#include "ui/framework/ui_types.h"
#include "../../../diagnostics/network/discovery_trace.h"
#include "discovery_ui.h"
#include "server_locator_platform.h"
#include "server_address.h"
#include "server_repository.h"
#include "featured_servers.h"
#include "server_browser_shortcuts.h"
#include "server_row_adapter.h"
#include "../session/transport_selector.h"
#include "../invites/invite_code.h"
#include "../platform/network_access.h"
#include "../platform/wireless_handoff.h"
#include "../platform/soc_udp_backend.h"
#include "../../ui/screens/server_browser/server_network_status.h"
#include "../../commands/native_types.h"
#include "../../hook_manager.h"
#include "../../internal.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../ui/screens/server_browser/server_browser_controls.h"
#include "../../ui/screens/server_browser/server_row_presentation.h"
#include "../../ui/screens/server_browser/server_form_screen.h"
#include "../../../diagnostics/network_debug.h"

enum {
    GRID_SCREEN_VTBL_SELECT_CHILD = 113,
};

using SetupFn = void (*)(void *);
using RenderFn = void (*)(void *, int, int, int);
using LabelsFn = void (*)(void *);
using StartWorldFn = void (*)(void *, int);
using DestructorFn = void *(*)(void *);

constinit static NuMC3DS_Hook setup_hook{};
constinit static NuMC3DS_Hook render_hook{};
constinit static NuMC3DS_Hook labels_hook{};
constinit static NuMC3DS_Hook start_world_hook{};
constinit static NuMC3DS_Hook activate_hook{};
constinit static NuMC3DS_Hook destructor_hook{};
constinit static NuMC3DS_Hook nav_hook{};
constinit static void *active_screen{};
constinit static u32 last_snapshot{};
constinit static u32 last_update_ms{};
constinit static u32 last_resolve_ms{};
constinit static int network_ready{};
constinit static ServerBrowserControls browser{};
static s32 edit_index = -1;
constinit static ServerEntry completed_entry{};
constinit static int completed_result{};
constinit static u32 silent_setup_vtable[116]{};
static s32 last_access_error = 1;
constinit static ServerEntry temporary_invite{};
constinit static int have_temporary_invite{};

static void silent_select(void *, int) {
}

static u32 now_ms() {
    return (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
}

static u32 hash_bytes(u32 hash, const u8 *bytes, u32 length) {
    for (u32 index = 0; index < length; index++) {
        hash ^= bytes[index];
        hash *= 16777619u;
    }
    return hash;
}

static u32 locator_snapshot(const ServerLocator *locator) {
    u32 hash = 2166136261u;
    if (!locator) {
        return hash;
    }
    hash = hash_bytes(hash, reinterpret_cast<const u8 *>(&locator->record_count), sizeof(locator->record_count));
    for (u32 index = 0; index < locator->record_count; index++) {
        const DiscoveryRecord *record = &locator->records[index];
        hash = hash_bytes(hash, reinterpret_cast<const u8 *>(&record->endpoint), sizeof(record->endpoint));
        hash = hash_bytes(hash, reinterpret_cast<const u8 *>(&record->protocol), sizeof(record->protocol));
        hash =
            hash_bytes(hash, reinterpret_cast<const u8 *>(&record->current_players), sizeof(record->current_players));
        hash =
            hash_bytes(hash, reinterpret_cast<const u8 *>(&record->maximum_players), sizeof(record->maximum_players));
        hash = hash_bytes(hash, reinterpret_cast<const u8 *>(record->name), sizeof(record->name));
        hash = hash_bytes(hash, reinterpret_cast<const u8 *>(record->world), sizeof(record->world));
    }
    return hash;
}

static void begin_screen(void *screen) {
    if (!screen || active_screen == screen) {
        return;
    }
    if (active_screen) {
        server_locator_platform_stop();
    }
    transport_selector_prepare_browser();
    wireless_handoff_begin(screen);
    transport_selector_set_browser_active(1);
    server_row_adapter_reset_connections();
    active_screen = screen;
    last_snapshot = 0;
    last_update_ms = 0;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_discovery_ui_screen_open(server_repository_saved_count()));
}

static void add_custom_entry(ServerLocator *locator, const ServerEntry *entry, u32 now) {
    DatagramEndpoint endpoint;
    if (locator && entry && server_address_request(entry->address, entry->port, now, &endpoint)) {
        server_locator_add_custom_server(locator, &endpoint);
    }
}

static void append_entry(void *screen, ServerLocator *locator, const ServerEntry *entry) {
    const DiscoveryRecord *status = nullptr;
    DatagramEndpoint endpoint;
    if (entry && server_address_lookup_cached(entry->address, entry->port, &endpoint)) {
        for (u32 candidate = 0; candidate < server_locator_count(locator); candidate++) {
            const DiscoveryRecord *record = server_locator_get(locator, candidate);
            if (datagram_endpoint_equal(&endpoint, &record->endpoint)) {
                status = record;
                break;
            }
        }
    }
    server_row_adapter_append_entry(screen, entry, status);
}

static void append_visible_rows(void *screen) {
    ServerLocator *locator = server_locator_platform_instance();
    if (browser.active_tab != 0) {
        server_row_adapter_clear(screen);
    }
    if (browser.active_tab == 0) {
        for (u32 index = 0; index < server_locator_count(locator); index++) {
            const DiscoveryRecord *record = server_locator_get(locator, index);
            if (!record->custom) {
                server_row_adapter_append_record(screen, record);
            }
        }
    } else {
        for (u32 index = 0; index < featured_server_count; index++) {
            append_entry(screen, locator, featured_server(index));
        }
        for (u32 index = 0; index < server_repository_saved_count(); index++) {
            append_entry(screen, locator, server_repository_saved(index));
        }
        if (have_temporary_invite) {
            server_row_adapter_append_entry(screen, &temporary_invite, nullptr);
        }
    }
}

static void start_locator(void *screen) {
    ServerLocator *locator = server_locator_platform_instance();
    u32 now = now_ms();
    begin_screen(screen);
    if (!wireless_handoff_ready(screen)) {
        return;
    }
    int access_result = network_access_update(now);
    if (access_result != DATAGRAM_OK) {
        s32 access_error = network_access_error();
        if (access_error != last_access_error) {
            last_access_error = access_error;
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                                  diagnostic_discovery_ui_access_wait(access_result, static_cast<u32>(access_error)));
        }
        last_update_ms = now;
        return;
    }
    last_access_error = 0;
    network_ready = 1;
    soc_udp_clear_error();
    int find_result = server_locator_platform_find((static_cast<u64>(now) << 32) | now, now);
    for (u32 index = 0; index < featured_server_count; index++) {
        add_custom_entry(locator, featured_server(index), now);
    }
    for (u32 index = 0; index < server_repository_saved_count(); index++) {
        add_custom_entry(locator, server_repository_saved(index), now);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_discovery_ui_services_started(find_result, server_repository_saved_count()));
    last_snapshot = locator_snapshot(locator);
    last_update_ms = now;
    last_resolve_ms = now;
}

static void update_locator(void *screen) {
    ServerLocator *locator = server_locator_platform_instance();
    u32 now = now_ms();
    if (!wireless_handoff_ready(screen)) {
        return;
    }
    if (network_access_update(now) != DATAGRAM_OK) {
        s32 access_error = network_access_error();
        if (access_error != last_access_error) {
            last_access_error = access_error;
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_discovery_ui_access_lost(static_cast<u32>(access_error)));
        }
        if (network_ready) {
            server_locator_platform_stop();
        }
        network_ready = 0;
        return;
    }
    if (!network_ready) {
        network_ready = 1;
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_discovery_ui_access_ready());
        start_locator(screen);
    }
    if (active_screen != screen) {
        start_locator(screen);
    }
    if (static_cast<u32>(now - last_update_ms) < 100u) {
        return;
    }
    if (!locator->finding) {
        if (static_cast<u32>(now - last_update_ms) >= 1000u) {
            start_locator(screen);
        }
        return;
    }
    last_update_ms = now;
    if (static_cast<u32>(now - last_resolve_ms) >= 1000u) {
        for (u32 index = 0; index < featured_server_count; index++) {
            add_custom_entry(locator, featured_server(index), now);
        }
        for (u32 index = 0; index < server_repository_saved_count(); index++) {
            add_custom_entry(locator, server_repository_saved(index), now);
        }
        last_resolve_ms = now;
    }
    {
        int update_result = server_locator_update(locator, now);
        if (update_result < 0) {
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_discovery_ui_update_failed(update_result));
        }
    }
    u32 current = locator_snapshot(locator);
    if (current != last_snapshot) {
        last_snapshot = current;
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_discovery_ui_list_changed(server_locator_count(locator)));
        reinterpret_cast<void (*)(void *)>(SEAM_SelectServerScreen_rebuild)(screen);
    }
}

static void dispatch_button(void *screen, int id);

static void form_complete(void *context, const ServerEntry *entry, int result) {
    if (context != active_screen || !entry) {
        return;
    }
    /* copy the data out of the form, Rebuilding or joining must wait until the browser renders again, outside the
       child's close callback */
    completed_entry = *entry;
    completed_result = result;
}

static void apply_form_result(void *screen) {
    ServerLocator *locator = server_locator_platform_instance();
    ServerEntry entry = completed_entry;
    int result = completed_result;
    if (!result || screen != active_screen) {
        return;
    }
    completed_result = 0;
    if (invite_code_parse(entry.address, nullptr) != INVITE_CODE_NOT_CODE) {
        if (result != SERVER_FORM_PLAY) {
            return;
        }
        temporary_invite = entry;
        if (!temporary_invite.name[0]) {
            copy_text_checked(temporary_invite.name, sizeof(temporary_invite.name), entry.address);
        }
        have_temporary_invite = 1;
        browser.active_tab = 1;
        edit_index = -1;
        reinterpret_cast<void (*)(void *)>(SEAM_SelectServerScreen_rebuild)(screen);
        const void *invite =
            server_row_adapter_connection(screen, featured_server_count + server_repository_saved_count());
        if (invite && transport_selector_select_connection(invite)) {
            server_locator_platform_stop();
            reinterpret_cast<StartWorldFn>(start_world_hook.trampoline)(
                screen, static_cast<int>(featured_server_count + server_repository_saved_count()) + 1);
        }
        return;
    }
    if (result == SERVER_FORM_DELETE) {
        if (edit_index < 0 || !server_repository_remove(static_cast<u32>(edit_index))) {
            return;
        }
        edit_index = -1;
        server_locator_platform_destroy();
        network_ready = 0;
        browser.active_tab = 1;
        reinterpret_cast<void (*)(void *)>(SEAM_SelectServerScreen_rebuild)(screen);
        return;
    }
    s32 saved_index = edit_index >= 0 ? edit_index : static_cast<s32>(server_repository_saved_count());
    if (!server_repository_save(&entry, edit_index)) {
        return;
    }
    edit_index = -1;
    add_custom_entry(locator, &entry, now_ms());
    browser.active_tab = 1;
    reinterpret_cast<void (*)(void *)>(SEAM_SelectServerScreen_rebuild)(screen);
    if (result == SERVER_FORM_SAVE) {
        return;
    }
    saved_index += static_cast<s32>(featured_server_count);
    if (result == SERVER_FORM_PLAY && saved_index >= 0 &&
        static_cast<u32>(saved_index) < server_row_adapter_count(screen)) {
        const void *connection = server_row_adapter_connection(screen, static_cast<u32>(saved_index));
        if (!connection || !transport_selector_select_connection(connection)) {
            return;
        }
        server_locator_platform_stop();
        reinterpret_cast<StartWorldFn>(start_world_hook.trampoline)(screen, saved_index + 1);
    }
}

static void open_form(void *screen, const ServerEntry *entry, s32 index) {
    edit_index = index;
    server_form_screen_open(screen, entry, form_complete, screen);
}

static void select_tab(void *screen, int tab) {
    if (browser.active_tab == tab) {
        return;
    }
    have_temporary_invite = 0;
    server_browser_controls_set_tab(&browser, tab);
    static_cast<UiGridScreenView *>(screen)->selected_child = tab;
    static_cast<UiGridScreenView *>(screen)->active = 1;
    static_cast<UiScreenView *>(screen)->selectable_selection = -1;

    reinterpret_cast<void (*)(void *)>(SEAM_SelectServerScreen_rebuild)(screen);
}

static void dispatch_button(void *screen, int id) {
    if (!screen || id <= 0) {
        return;
    }
    if (id == SERVER_BROWSER_ADD && browser.active_tab == 1) {
        ui_play_button_sound(screen);
        open_form(screen, nullptr, -1);
    } else if (id >= SERVER_BROWSER_EDIT_BASE && browser.active_tab == 1) {
        u32 index = static_cast<u32>(id - SERVER_BROWSER_EDIT_BASE);
        const ServerEntry *entry = server_repository_saved(index);
        if (entry) {
            ui_play_button_sound(screen);
            open_form(screen, entry, static_cast<s32>(index));
        }
    } else if (id >= SERVER_BROWSER_NEARBY && id <= SERVER_BROWSER_SAVED) {
        ui_play_button_sound(screen);
        select_tab(screen, id - SERVER_BROWSER_NEARBY);
    } else {
        if (id <= 0) {
            return;
        }
        const void *connection = server_row_adapter_connection(screen, static_cast<u32>(id - 1));
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_discovery_ui_row_selected(id, connection != nullptr));
        if (!connection || !transport_selector_select_connection(connection)) {
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_discovery_ui_selection_failed(id));
            return;
        }
        server_locator_platform_stop();
        ui_play_button_sound(screen);
        reinterpret_cast<StartWorldFn>(start_world_hook.trampoline)(screen, id);
    }
}

static void on_start_world(void *screen, int id) {
    if (screen != active_screen) {
        ui_play_button_sound(screen);
        reinterpret_cast<StartWorldFn>(start_world_hook.trampoline)(screen, id);
        return;
    }
    dispatch_button(screen, id);
}

static void on_activate(void *screen) {
    if (screen != active_screen) {
        reinterpret_cast<void (*)(void *)>(activate_hook.trampoline)(screen);
        return;
    }
    void *container;
    container = static_cast<UiGridScreenView *>(screen)->container.object;
    int index = static_cast<UiGridScreenView *>(screen)->selected_child;
    if (!container || index < 0) {
        reinterpret_cast<void (*)(void *)>(activate_hook.trampoline)(screen);
        return;
    }
    UiSharedVector *children = &static_cast<UiContainerView *>(container)->children;
    if (static_cast<u32>(index) >= ui_container_child_count(container)) {
        reinterpret_cast<void (*)(void *)>(activate_hook.trampoline)(screen);
        return;
    }
    if (!server_browser_controls_is_heading(children->begin[index].object)) {
        dispatch_button(screen, ui_button_id(children->begin[index].object));
    }
}

static void on_setup(void *screen) {
    begin_screen(screen);
    int selection = browser.controls.screen == screen ? static_cast<UiGridScreenView *>(screen)->selected_child
                                                      : browser.active_tab;
    server_browser_controls_destroy(&browser);
    void *original_vtable = *static_cast<void **>(screen);
    cp(silent_setup_vtable, original_vtable, sizeof(silent_setup_vtable));
    silent_setup_vtable[GRID_SCREEN_VTBL_SELECT_CHILD] = reinterpret_cast<u32>(silent_select);
    *static_cast<void **>(screen) = silent_setup_vtable;
    reinterpret_cast<SetupFn>(setup_hook.trampoline)(screen);
    *static_cast<void **>(screen) = original_vtable;
    server_browser_controls_build(&browser, screen);
    void *container = static_cast<UiGridScreenView *>(screen)->container.object;
    u32 count = ui_container_child_count(container);
    if (selection < 0 || static_cast<u32>(selection) >= count) {
        selection = browser.active_tab;
    }
    server_browser_controls_select_child(screen, static_cast<u32>(selection));
    server_browser_shortcuts_attach(screen, &browser.active_tab, dispatch_button);
}

static void on_render(void *screen, int x, int y, int mask) {
    reinterpret_cast<RenderFn>(render_hook.trampoline)(screen, x, y, mask);
    if (mask & UI_SCREEN_BOTTOM) {
        update_locator(screen);
        server_network_status_draw(screen);
        apply_form_result(screen);
    }
}

static void dispatch_navigation(void *screen, int button) {
    u32 r;

    if (screen != active_screen) {
        reinterpret_cast<void (*)(void *, int)>(nav_hook.trampoline)(screen, button);
        return;
    }

    int is_ok = (button >= 0 && static_cast<UiScreenView *>(screen)->confirm_binding == static_cast<s16>(button));
    if (is_ok) {
        reinterpret_cast<void (*)(void *, int)>(nav_hook.trampoline)(screen, button);
        return;
    }

    UiIntVector *rows = &static_cast<UiGridScreenView *>(screen)->row_widths;
    u32 row_count = (rows->begin && rows->end) ? static_cast<u32>(rows->end - rows->begin) : 0;
    if (row_count == 0) {
        row_count = 1;
    }

    int is_up = (button >= 0 && static_cast<UiScreenView *>(screen)->up_binding == static_cast<s16>(button));
    int is_down = (button >= 0 && static_cast<UiScreenView *>(screen)->down_binding == static_cast<s16>(button));
    int is_left = (button >= 0 && static_cast<UiScreenView *>(screen)->left_binding == static_cast<s16>(button));
    int is_right = (button >= 0 && static_cast<UiScreenView *>(screen)->right_binding == static_cast<s16>(button));

    if (!is_up && !is_down && !is_left && !is_right) {
        reinterpret_cast<void (*)(void *, int)>(nav_hook.trampoline)(screen, button);
        return;
    }

    int cur_child = static_cast<UiGridScreenView *>(screen)->selected_child;
    int cur_row = 0;
    int cur_col = 0;
    u32 offset = 0;
    if (cur_child >= 0 && rows->begin && row_count > 0) {
        for (r = 0; r < row_count; r++) {
            u32 width = static_cast<u32>(rows->begin[r]);
            if (static_cast<u32>(cur_child) < offset + width) {
                cur_row = static_cast<int>(r);
                cur_col = static_cast<int>(static_cast<u32>(cur_child) - offset);
                break;
            }
            offset += width;
        }
        if (r >= row_count) {
            cur_row = static_cast<int>(row_count) - 1;
            cur_col = 0;
        }
    }

    if (static_cast<UiGridScreenView *>(screen)->active) {
        if (is_left) {
            if (cur_col > 0) {
                cur_col--;
                offset = 0;
                for (r = 0; r < static_cast<u32>(cur_row) && r < row_count; r++) {
                    offset += static_cast<u32>(rows->begin[r]);
                }
                server_browser_controls_select_child(screen, offset + static_cast<u32>(cur_col));
            }
            return;
        }
        if (is_right) {
            int cols = (cur_row < static_cast<int>(row_count)) ? rows->begin[cur_row] : 1;
            if (cur_col < cols - 1) {
                cur_col++;
                offset = 0;
                for (r = 0; r < static_cast<u32>(cur_row) && r < row_count; r++) {
                    offset += static_cast<u32>(rows->begin[r]);
                }
                server_browser_controls_select_child(screen, offset + static_cast<u32>(cur_col));
            }
            return;
        }
        if (is_down) {
            if (cur_row < static_cast<int>(row_count) - 1) {
                int target_row = cur_row + 1;
                int target_cols = rows->begin[target_row];
                int target_col = (cur_row == 0) ? 0 : cur_col;
                if (target_col >= target_cols) {
                    target_col = target_cols - 1;
                }
                offset = 0;
                for (r = 0; r < static_cast<u32>(target_row); r++) {
                    offset += static_cast<u32>(rows->begin[r]);
                }
                server_browser_controls_select_child(screen, offset + static_cast<u32>(target_col));
            } else {
                server_browser_controls_select_child(screen, static_cast<u32>(browser.active_tab));
            }
            return;
        }
        if (is_up) {
            if (cur_row > 0) {
                int target_row = cur_row - 1;
                int target_cols = rows->begin[target_row];
                int target_col = (target_row == 0) ? browser.active_tab : cur_col;
                if (target_col >= target_cols) {
                    target_col = target_cols - 1;
                }
                offset = 0;
                for (r = 0; r < static_cast<u32>(target_row); r++) {
                    offset += static_cast<u32>(rows->begin[r]);
                }
                server_browser_controls_select_child(screen, offset + static_cast<u32>(target_col));
            } else {
                {
                    int target_row = static_cast<int>(row_count) - 1;
                    offset = 0;
                    for (r = 0; r < static_cast<u32>(target_row); r++) {
                        offset += static_cast<u32>(rows->begin[r]);
                    }
                    server_browser_controls_select_child(screen, offset);
                }
            }
            return;
        }
    } else {
        if (is_up) {
            int target_row = static_cast<int>(row_count) - 1;
            offset = 0;
            for (r = 0; r < static_cast<u32>(target_row); r++) {
                offset += static_cast<u32>(rows->begin[r]);
            }
            if (target_row == 0) {
                server_browser_controls_select_child(screen, 1);
            } else {
                server_browser_controls_select_child(screen, offset);
            }
            return;
        }
        if (is_down) {
            server_browser_controls_select_child(screen, 1);
            return;
        }
        return;
    }
}

static void on_nav(void *screen, int button) {
    int grid_active = static_cast<UiGridScreenView *>(screen)->active;
    int child = static_cast<UiGridScreenView *>(screen)->selected_child;
    int selection = static_cast<UiScreenView *>(screen)->selectable_selection;
    int direction = button >= 0 && (static_cast<UiScreenView *>(screen)->up_binding == button ||
                                    static_cast<UiScreenView *>(screen)->down_binding == button ||
                                    static_cast<UiScreenView *>(screen)->left_binding == button ||
                                    static_cast<UiScreenView *>(screen)->right_binding == button);
    dispatch_navigation(screen, button);
    if (screen == active_screen && direction &&
        (grid_active != static_cast<UiGridScreenView *>(screen)->active ||
         child != static_cast<UiGridScreenView *>(screen)->selected_child ||
         selection != static_cast<UiScreenView *>(screen)->selectable_selection)) {
        ui_play_button_sound(screen);
    }
}

static void on_labels(void *screen) {
    begin_screen(screen);
    // Nintendo's user-text filter masks @ selectors in server descriptions
    reinterpret_cast<LabelsFn>(labels_hook.trampoline)(screen);
    append_visible_rows(screen);
}

static void *on_destructor(void *screen) {
    if (active_screen == screen) {
        have_temporary_invite = 0;
        server_locator_platform_stop();
        wireless_handoff_end(screen);
        if (transport_selector_kind() != TRANSPORT_IP) {
            network_access_release();
        }
        transport_selector_set_browser_active(0);
        active_screen = nullptr;
        completed_result = 0;
        edit_index = -1;
        last_snapshot = 0;
        last_update_ms = 0;
        network_ready = 0;
        server_network_status_reset();
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_discovery_ui_screen_close());
    }
    server_browser_shortcuts_detach(screen);
    server_browser_controls_destroy(&browser);
    browser.active_tab = 0;
    return (reinterpret_cast<DestructorFn>(destructor_hook.trampoline))(screen);
}

static int install_hook(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 expected0, u32 expected1, int failure) {
    return hook_install_pair(hook, target, reinterpret_cast<void *>(replacement), expected0, expected1) ? failure : 0;
}

/* the activation plays its own click, even when the form closes before joining */
static void join_transition_sound() {
}

int discovery_ui_install() {
    server_locator_platform_instance();
    server_repository_load();
    int result = server_row_presentation_install();
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_SelectServerScreen_joinSoundCall, 0xEBFF1E1Eu,
                                     reinterpret_cast<u32>(join_transition_sound));
    if (result) {
        return result;
    }
    result = install_hook(&setup_hook, SEAM_SelectServerScreen_setupPositions, reinterpret_cast<u32>(on_setup),
                          0xE92D4FF0u, 0xE1A04000u, -81);
    if (result) {
        return result;
    }
    result = install_hook(&render_hook, SEAM_SelectServerScreen_render, reinterpret_cast<u32>(on_render), 0xE92D40F0u,
                          0xE3130040u, -82);
    if (result) {
        return result;
    }
    result = install_hook(&labels_hook, SEAM_SelectServerScreen_appendLabels, reinterpret_cast<u32>(on_labels),
                          0xE92D4FF0u, 0xE24DD044u, -83);
    if (result) {
        return result;
    }
    result = install_hook(&destructor_hook, SEAM_SelectServerScreen_dtor, reinterpret_cast<u32>(on_destructor),
                          0xE59FC078u, 0xE92D4070u, -85);
    if (result) {
        return result;
    }
    result = install_hook(&start_world_hook, SEAM_ClientInstance_startExternalNetworkWorld,
                          reinterpret_cast<u32>(on_start_world), 0xE92D43F0u, 0xE1A06001u, -84);
    if (result) {
        return result;
    }
    result = install_hook(&nav_hook, SEAM_ScrollingPaneScreen_handleDirection, reinterpret_cast<u32>(on_nav),
                          0xE92D41F0u, 0xE1A04000u, -87);
    if (result) {
        return result;
    }
    return install_hook(&activate_hook, SEAM_SelectServerScreen_activateSelected, reinterpret_cast<u32>(on_activate),
                        0xE59010A8u, 0xE5902120u, -86);
}
