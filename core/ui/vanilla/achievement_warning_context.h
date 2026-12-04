#ifndef NUMC3DS_ACHIEVEMENT_WARNING_CONTEXT_H
#define NUMC3DS_ACHIEVEMENT_WARNING_CONTEXT_H

enum UiAchievementWarningKind {
    UI_ACHIEVEMENT_WARNING_NONE,
    UI_ACHIEVEMENT_WARNING_CREATE_WORLD,
    UI_ACHIEVEMENT_WARNING_IN_GAME
};

/* the native warning constructor has no caller context, keep the context
 * active only around the synchronous stock screen creation call */
void achievement_warning_begin(UiAchievementWarningKind kind);
void achievement_warning_end_construction();
const char *achievement_warning_construction_message();
void achievement_warning_bind_object(void *warning);

int achievement_warning_is_in_game(const void *warning);
void achievement_warning_clear_active();

#endif
