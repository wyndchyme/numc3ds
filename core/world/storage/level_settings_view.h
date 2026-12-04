#ifndef NUMC3DS_LEVEL_SETTINGS_VIEW_H
#define NUMC3DS_LEVEL_SETTINGS_VIEW_H

#include "rt.h"

struct LevelSettingsView {
    u32 seed;
    int game_type;
    int difficulty;
    u8 difficulty_option;
    u8 reserved0d[3];
    int generator;
    u8 achievements_disabled;
    u8 day_cycle_stop;
    u8 reserved16[2];
    int dimension;
    int time;
    u8 education_world;
    u8 native_flags[3];
    u8 commands_enabled;
    u8 texture_packs_required;
    u8 reserved26[2];
    int spawn[3];
    u8 reserved34[0x20];
    float lightning;
    float rain;
    u8 reserved5c[0x10];
    u8 world_size;
    u8 reserved6d[0x1B];
    u8 game_rules[0x20];
};

static_assert(offsetof(LevelSettingsView, spawn) == 0x28, "LevelSettings spawn");
static_assert(offsetof(LevelSettingsView, lightning) == 0x54, "LevelSettings lightning");
static_assert(offsetof(LevelSettingsView, rain) == 0x58, "LevelSettings rain");
static_assert(offsetof(LevelSettingsView, world_size) == 0x6C, "LevelSettings world size");
static_assert(offsetof(LevelSettingsView, game_rules) == 0x88, "LevelSettings game rules");
static_assert(sizeof(LevelSettingsView) == 0xA8, "LevelSettings size");

#endif
