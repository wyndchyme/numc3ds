#include "ui/framework/ui_types.h"
#include "../../../diagnostics/ui/session_trace.h"
#include "world_settings_ui.h"
#include "world_settings_text.h"
#include "ui_seam_bridge.h"
#include "hook_manager.h"
#include "state.h"
#include "ui_localize.h"
#include "world_transfer/world_summary.h"
#include "network_debug.h"

void world_settings_text_completed(void *screen, void *control) {
    if (!screen || screen != world_settings_current_screen() || world_settings_current_kind() != 2 ||
        (static_cast<UiWorldSettingsScreenView *>(screen))->world_name.object != control) {
        return;
    }
    const char *text = reinterpret_cast<const char *>((static_cast<UiTextInputView *>(control))->text);
    unsigned length = *reinterpret_cast<const unsigned *>(text - 4);
    const char *summary = static_cast<const char *>(screen) + SEAM_EditWorldScreen_displayNameOffset;
    unsigned size = length < 30 ? length : 30;
    int saved = size != 0;
    for (unsigned i = 0; i < size && saved; i++) {
        saved = summary[i] == text[i];
    }
    if (saved && size < 30) {
        saved = summary[size] == 0;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_world_settings_text_world_name_completed(saved, length));
    if (!saved) {
        return;
    }
    wt_summary_invalidate_world(static_cast<const char *>(screen) + SEAM_EditWorldScreen_worldNameOffset);
    char title[320];
    const char *arguments[] = {text};
    ui_localized_format(title, sizeof(title), "createWorldScreen.header.editLocal", "Edit %s", arguments, 1);
    /* ScrollingPaneScreen keeps its header string at +0xE0 */
    ui_seam_string_set(reinterpret_cast<u8 *>(&(static_cast<UiScreenTitleView *>(screen))->title), title);
}

static void *init_summary_name(void *value, const char *name, void *scratch) {
    /* LevelSummary stores the display name in a fixed 30-byte array */
    char bounded[31];
    unsigned size = 0;
    while (size < sizeof(bounded) - 1 && name[size]) {
        bounded[size] = name[size];
        size++;
    }
    bounded[size] = 0;
    return (reinterpret_cast<StrCtor>(SEAM_StrCtor))(value, bounded, scratch);
}

int world_settings_text_install() {
    return hook_manager_patch_call(SEAM_EditWorldScreen_initSummaryNameCall, 0xFA00DCCCu,
                                   reinterpret_cast<u32>(init_summary_name));
}
