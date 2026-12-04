#include "sd_logger.h"
#include "messages.h"
#include "../core/state.h"

struct Message {
    const char *text;
    unsigned length;
};

#define MESSAGE(text) {text, sizeof(text) - 1u}
static const Message messages[] = {
    [DIAGNOSTIC_RESOURCES_READY] = MESSAGE("NuMC3DS resources ready\n"),
    [DIAGNOSTIC_CREATIVE_CATEGORY_ALLOCATION_FAILED] = MESSAGE("NuMC3DS creative category allocation failed\n"),
    [DIAGNOSTIC_CHAT_MESSAGE_SENT] = MESSAGE("NuMC3DS chat: message sent\n"),
    [DIAGNOSTIC_WORLD_PACK_SAVE_FAILED] = MESSAGE("NuMC3DS: could not save the new world's resource pack stack\n"),
    [DIAGNOSTIC_WORLD_PACK_MIGRATION_FAILED] = MESSAGE("NuMC3DS: could not migrate the world's resource pack stack\n"),
    [DIAGNOSTIC_WORLD_RESOURCE_PACK_PREPARATION_FAILED] = MESSAGE("NuMC3DS: world resource pack preparation failed\n"),
    [DIAGNOSTIC_RENDER_DISTANCE_CHOICES_ALLOCATION_FAILED] =
        MESSAGE("NuMC3DS: render-distance choices allocation failed\n"),
    [DIAGNOSTIC_TRANSFER_WORLD_LIST_HOOK_FAILED] = MESSAGE("NuMC3DS transfer: world-list hook failed\n"),
    [DIAGNOSTIC_TRANSFER_SUMMARY_OPTIMIZATIONS_DISABLED] =
        MESSAGE("NuMC3DS transfer: summary optimizations disabled\n"),
    [DIAGNOSTIC_TRANSFER_WORLD_THUMBNAILS_DISABLED] = MESSAGE("NuMC3DS transfer: world thumbnails disabled\n"),
    [DIAGNOSTIC_UI_BUTTON_COLOR_HOOK_FAILED] = MESSAGE("NuMC3DS UI: button color hook failed\n"),
    [DIAGNOSTIC_UI_TEXT_COLOR_HOOK_FAILED] = MESSAGE("NuMC3DS UI: text color hook failed\n"),
    [DIAGNOSTIC_UI_CENTERED_TEXT_COLOR_HOOK_FAILED] = MESSAGE("NuMC3DS UI: centered text color hook failed\n"),
    [DIAGNOSTIC_UI_CENTERED_AT_TEXT_COLOR_HOOK_FAILED] = MESSAGE("NuMC3DS UI: centered-at text color hook failed\n"),
    [DIAGNOSTIC_UI_OPTION_TEXT_COLOR_HOOK_FAILED] = MESSAGE("NuMC3DS UI: option text color hook failed\n"),
    [DIAGNOSTIC_UI_CONTAINER_LABEL_HOOK_FAILED] = MESSAGE("NuMC3DS UI: container label hook failed\n"),
    [DIAGNOSTIC_INVENTORY_CURSOR_CREATION_FAILED] = MESSAGE("NuMC3DS inventory: cursor texture could not be created\n"),
    [DIAGNOSTIC_UI_HAND_RENDERER_HOOK_FAILED] = MESSAGE("NuMC3DS UI: hand renderer hook failed\n"),
    [DIAGNOSTIC_UI_TOP_HUD_RENDERER_HOOK_FAILED] = MESSAGE("NuMC3DS UI: top HUD renderer hook failed\n"),
    [DIAGNOSTIC_UI_OFFHAND_GETARMORSLOT_HOOK_FAILED] = MESSAGE("NuMC3DS UI: offhand getArmorSlot hook failed\n"),
    [DIAGNOSTIC_UI_OFFHAND_SETITEMSLOT_HOOK_FAILED] = MESSAGE("NuMC3DS UI: offhand setItemSlot hook failed\n"),
    [DIAGNOSTIC_UI_OFFHAND_SETUPNAV_HOOK_FAILED] = MESSAGE("NuMC3DS UI: offhand setupNav hook failed\n"),
    [DIAGNOSTIC_UI_OFFHAND_GETITEM_HOOK_FAILED] = MESSAGE("NuMC3DS UI: offhand getItem hook failed\n"),
    [DIAGNOSTIC_UI_OFFHAND_ISVALIDSLOT_HOOK_FAILED] = MESSAGE("NuMC3DS UI: offhand isValidSlot hook failed\n"),
    [DIAGNOSTIC_UI_OFFHAND_GETMAXSTACK_HOOK_FAILED] = MESSAGE("NuMC3DS UI: offhand getMaxStack hook failed\n"),
    [DIAGNOSTIC_UI_OPTIONS_CATEGORY_HOOK_FAILED] = MESSAGE("NuMC3DS UI: options category hook failed\n"),
    [DIAGNOSTIC_UI_OPTIONS_SELECT_HOOK_FAILED] = MESSAGE("NuMC3DS UI: options select hook failed\n"),
    [DIAGNOSTIC_UI_OPTIONS_VECTOR_PUSH_HOOK_FAILED] = MESSAGE("NuMC3DS UI: options vector push hook failed\n"),
    [DIAGNOSTIC_UI_SLIDER_TOUCH_HOOK_FAILED] = MESSAGE("NuMC3DS UI: slider touch hook failed\n"),
    [DIAGNOSTIC_UI_OPTIONS_RENDER_HOOK_FAILED] = MESSAGE("NuMC3DS UI: options render hook failed\n"),
    [DIAGNOSTIC_UI_OPTION_LABEL_HOOK_FAILED] = MESSAGE("NuMC3DS UI: option label hook failed\n"),
    [DIAGNOSTIC_UI_OPTIONS_BUTTON_HOOK_FAILED] = MESSAGE("NuMC3DS UI: options button hook failed\n"),
    [DIAGNOSTIC_UI_WARNING_BUTTON_HOOK_FAILED] = MESSAGE("NuMC3DS UI: warning button hook failed\n"),
    [DIAGNOSTIC_OPTION_HIDE_HAND_TOGGLED] = MESSAGE("NuMC3DS option: Hide Hand toggled\n"),
    [DIAGNOSTIC_OPTION_HIDE_HUD_TOGGLED] = MESSAGE("NuMC3DS option: Hide HUD toggled\n"),
    [DIAGNOSTIC_OPTION_FRAME_GRAPH_TOGGLED] = MESSAGE("NuMC3DS option: Frame-time graph toggled\n"),
    [DIAGNOSTIC_OPTION_SD_LOGGING_TOGGLED] = MESSAGE("NuMC3DS option: SD Logging toggled\n"),
    [DIAGNOSTIC_WORLD_LOADING_STARTED] = MESSAGE("NuMC3DS: World loading started\n"),
    [DIAGNOSTIC_WORLD_LOADING_FINISHED] = MESSAGE("NuMC3DS: World loading finished\n"),
    [DIAGNOSTIC_WORLD_SETTINGS_HOOK_FAILED] = MESSAGE("NuMC3DS chat: world settings hook failed\n"),
    [DIAGNOSTIC_CREATE_WORLD_START_HOOK_FAILED] = MESSAGE("NuMC3DS chat: create-world start hook failed\n"),
    [DIAGNOSTIC_ACHIEVEMENT_WARNING_HOOK_FAILED] = MESSAGE("NuMC3DS chat: achievement warning hook failed\n"),
    [DIAGNOSTIC_WORLD_CHEATS_SAVE_FAILED] = MESSAGE("NuMC3DS: could not save world Cheats setting\n"),
    [DIAGNOSTIC_CHAT_MESSAGE_RECEIVED] = MESSAGE("NuMC3DS chat: message received\n"),
    [DIAGNOSTIC_KEYBOARD_CHAT_OPEN_REQUESTED] = MESSAGE("NuMC3DS keyboard: chat open requested\n"),
    [DIAGNOSTIC_KEYBOARD_CHAT_OPEN_FAILED] = MESSAGE("NuMC3DS keyboard: chat open failed\n"),
    [DIAGNOSTIC_KEYBOARD_SUBMIT_CALLBACK] = MESSAGE("NuMC3DS keyboard: submit callback\n"),
    [DIAGNOSTIC_KEYBOARD_IME_ALLOCATION_FAILED] = MESSAGE("NuMC3DS keyboard: IME allocation failed\n"),
    [DIAGNOSTIC_KEYBOARD_IME_INITIALIZATION_FAILED] = MESSAGE("NuMC3DS keyboard: IME initialization failed\n"),
    [DIAGNOSTIC_KEYBOARD_SEND_HIT] = MESSAGE("NuMC3DS keyboard: Send hit\n"),
    [DIAGNOSTIC_CHAT_CONTROLLER_INPUT_HOOK_FAILED] = MESSAGE("NuMC3DS chat: controller input hook failed\n"),
    [DIAGNOSTIC_READY] = MESSAGE("NuMC3DS ready\n"),
    [DIAGNOSTIC_INCOMPATIBLE_HOST_ABI] = MESSAGE("NuMC3DS: incompatible host ABI\n"),
};
#undef MESSAGE

void diagnostic_host_message(const NuMC3DS_HostAbi *host, DiagnosticMessage message) {
    if (!host || !host->debug_string || static_cast<unsigned>(message) >= DIAGNOSTIC_MESSAGE_COUNT) {
        return;
    }
    const Message *entry = &messages[message];
    host->debug_string(entry->text, entry->length);
}

void diagnostic_message(DiagnosticMessage message) {
    if (!sd_logger_enabled()) {
        return;
    }
    if (!s || s == reinterpret_cast<State *>(0xFFFFFFFFu)) {
        return;
    }
    diagnostic_host_message(&s->host, message);
}

void diagnostic_initialization_failure(const char *subsystem, unsigned index, int result) {
    char line[160] = {};
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS initialization failed: ");
    append(line, sizeof(line), &length, subsystem);
    append(line, sizeof(line), &length, " index=");
    append_int(line, sizeof(line), &length, static_cast<int>(index));
    append(line, sizeof(line), &length, " result=");
    append_int(line, sizeof(line), &length, result);
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}
