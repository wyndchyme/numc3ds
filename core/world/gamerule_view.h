#ifndef NUMC3DS_GAMERULE_VIEW_H
#define NUMC3DS_GAMERULE_VIEW_H

#include "rt.h"

enum { GAME_RULE_BOOL = 1, GAME_RULE_INT = 2, GAME_RULE_FLOAT = 3 };

struct GameRuleView {
    u8 should_save;
    u8 allow_command;
    u8 type;
    u8 reserved03[0x1];
    union {
        u8 boolean;
        int integer;
        float real;
    } value;
};

static_assert(offsetof(GameRuleView, should_save) == 0x0, "GameRuleView.should_save");
static_assert(offsetof(GameRuleView, allow_command) == 0x1, "GameRuleView.allow_command");
static_assert(offsetof(GameRuleView, type) == 0x2, "GameRuleView.type");
static_assert(offsetof(GameRuleView, value) == 0x4, "GameRuleView.value");

struct GameRuleTreeNodeView {
    u8 reserved00[0x10];
    char *name;
    GameRuleView rule;
};

static_assert(offsetof(GameRuleTreeNodeView, name) == 0x10, "GameRuleTreeNodeView.name");
static_assert(offsetof(GameRuleTreeNodeView, rule) == 0x14, "GameRuleTreeNodeView.rule");

#endif
