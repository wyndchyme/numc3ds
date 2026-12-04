#include "ui_localize.h"
#include "achievement_warning_context.h"

struct AchievementWarningContext {
    UiAchievementWarningKind constructing;
    UiAchievementWarningKind active;
    void *active_object;
};

constinit static AchievementWarningContext warning_context{};

void achievement_warning_begin(UiAchievementWarningKind kind) {
    warning_context.constructing = kind;
}

void achievement_warning_end_construction() {
    warning_context.constructing = UI_ACHIEVEMENT_WARNING_NONE;
}

const char *achievement_warning_construction_message() {
    static char message[256];
    if (warning_context.constructing == UI_ACHIEVEMENT_WARNING_IN_GAME) {
        ui_localized_label(message, sizeof(message), "numc3ds.warning.cheatsSave",
                           "Achievements for this world will be permanently disabled because Cheats are enabled. "
                           "The game will save if you continue.");
        return message;
    }
    if (warning_context.constructing == UI_ACHIEVEMENT_WARNING_CREATE_WORLD) {
        ui_localized_label(message, sizeof(message), "numc3ds.warning.cheatsCreate",
                           "Achievements for this world will be permanently disabled because Cheats are enabled. Continue?");
        return message;
    }
    return nullptr;
}

void achievement_warning_bind_object(void *warning) {
    if (warning_context.constructing != UI_ACHIEVEMENT_WARNING_IN_GAME) {
        return;
    }
    warning_context.active = UI_ACHIEVEMENT_WARNING_IN_GAME;
    warning_context.active_object = warning;
}

int achievement_warning_is_in_game(const void *warning) {
    return warning && warning_context.active_object == warning &&
           warning_context.active == UI_ACHIEVEMENT_WARNING_IN_GAME;
}

void achievement_warning_clear_active() {
    warning_context.active = UI_ACHIEVEMENT_WARNING_NONE;
    warning_context.active_object = nullptr;
}
