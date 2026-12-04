#ifndef NUMC3DS_RT_H
#define NUMC3DS_RT_H
#include <stddef.h>
#include <3ds/types.h>
#include "../include/numc3ds_abi.h"
#include "game_types.h"
#include "seams.h"
#include "util/string_util.h"
#include "util/math_util.h"

enum { NATIVE_VTBL_DELETE = 1 };

enum {
    MAGIC = 0x5452754E,
    CHAT = 3,
    ORIGINALS = 32,
    WORLD_GAMERULE_CONTROLS = 8,
    WORLD_CHEATS = 0x3f0,
    OPTIONS_CHEATS = 0x3f1,
    OPTIONS_ALWAYS_DAY = 0x3f2,
    OPTIONS_HIDE_HAND = 0x3f3,
    OPTIONS_HIDE_HUD = 0x3f4,
    OPTIONS_FOG = 0x3f5,
    OPTIONS_FRAME_GRAPH = 0x3f6,
    OPTIONS_SD_LOGGING = 0x3f7,
    OPTIONS_TAB_DEBUG = 0x3f8,
    OPTIONS_LABEL_CAP = 48,
    MAX_TEXT = 120,
    HISTORY = 100,
    SOURCE_TEXT = 31,
    WRAPPED_LINES = 120,
    CHAT_VISIBLE_LINES = 11,
    PASSIVE_CHAT_VISIBLE_LINES = 4,
    AUTOCOMPLETE_MAX_OPTIONS = 64,
    AUTOCOMPLETE_VISIBLE_LINES = 12,
    AUTOCOMPLETE_TEXT = 64,
    PROGRESS_TIP_LINES = 5,
    EXEC_TARGET_CAPACITY = 128
};

struct Shared {
    void *object, *control;
};
struct Rect {
    int x, y, w, h;
};
struct Color {
    float r, g, b, a;
};
struct HistoryEntry {
    unsigned char type;
    unsigned char reserved[3];
    u32 age;
    char source[SOURCE_TEXT + 1];
    char *message;
};
struct UiCachedText {
    u32 handle;
    int width;
    u8 ready, reserved[3];
    void *font;
    char text[152];
};
struct UiMeshCache {
    u32 words[25];
    void *texture;
    u8 ready, reserved[3];
};
struct UiXpProgressBar {
    UiMeshCache empty, fill;
    void *material, *texture;
    int texture_width, texture_height, source_fill;
    u8 ready, reserved[3];
};
struct UiProgressTips {
    u32 lines[PROGRESS_TIP_LINES];
    int widths[PROGRESS_TIP_LINES];
    u32 next_change, rng;
    int current;
    u8 line_count, reserved[3];
};
struct NameId {
    const char *name;
    int id;
};

using ClearInventoryFn = int (*)(void *, int);
using GetShortFn = int (*)(void *, void *);
using HasCommandsEnabled = int (*)(void *);
using RuleGetBoolFn = int (*)(void *);
using InvAddItemFn = int (*)(void *, void *);
using IsNullFn = int (*)(void *);
using LevelGetInt = int (*)(void *);
using ListSizeFn = int (*)(void *);
using AllowsHotbarInputFn = int (*)(void *);
using ButtonIsPressedFn = int (*)(void *, int, int);
using ClientInputLookupFn = int (*)(void *, void *);
using SetBlockIdDataFn = int (*)(void *, void *, unsigned char *, unsigned char, int, void *);
using SignedDivide = int (*)(int, int);
using TopSolidFn = int (*)(void *, void *, int);
using RequestCommandExecution = u32 (*)(void *, void **, void *, void *);
using HashCodeFn = unsigned (*)(const char *);
using GetPermissionsLevel = unsigned char (*)(void *);
using AddEffectFn = void (*)(void *, void *);
using AppendTagFn = void (*)(void *, void *);
using BuildSpawnFn = void (*)(u32 *, u32 *, u32 *, u32 *);
using ChunkBlockPosCtorFn = void (*)(void *, void *);
using ChunkPosCtorFn = void (*)(void *, void *);
using ContainerAddChild = void (*)(void *, void *, int);
using CopyEntityName = void (*)(void *, void *);
using CreateWorldStart = void (*)(void *, void *);
using EffectCtorFn = void (*)(void *, int, int, int, int, int);
using EntityTeleport = void (*)(void *, const float *, int, int);
using FillRect = void (*)(void *, int, int, int, int, const Color *);
using GuiShaderColorFn = void (*)(void *, const void *);
using GetBlockIdFn = void (*)(unsigned char *, void *, void *);
using GetBlockIdAndDataFn = void (*)(unsigned char *, void *, void *);
using GuiButtonBuildBackground = void (*)(void *);
using HudButtonFactory = void (*)(Shared *, void *, unsigned char *, int *, int *, int *, int *);
using HudButtonSkin = void (*)(void *, void *, void *, Rect *, Rect *, Rect *, Rect *, Rect *, int, int, int, int);
using LevelSetInt = void (*)(void *, int);
using LevelDestroyBlockFn = void (*)(void *, void *, const int *, int);
using LocalizationGetFn = void *(*)(void *, void *, void *);
using OptionsSetIntFn = void (*)(void *, const void *, int);
using OptionsGetFloatFn = float(__attribute__((pcs("aapcs-vfp"))) *)(void *, const void *);
using LoopbackSend = void (*)(void *, void *);
using PacketDtor = void (*)(void *);
using PlayerSetGameType = void (*)(void *, int);
using PlayerSetRespawnPositionFn = void (*)(void *, const int *, int);
using PushFn = void (*)(void *, Shared *);
using ReleaseFn = void (*)(Shared *);
using PutListFn = void (*)(void *, void *, void *);
using PutShortFn = void (*)(void *, void *, int);
using ResourceLocationCtor = void (*)(void *, const char *, int);
using RuleSetBoolFn = void (*)(void *, int);
using RuleSetIntFn = void (*)(void *, int);
using SetCommandsEnabled = void (*)(void *, int);
using SetPermissionsLevel = void (*)(void *, unsigned char);
using StrAssign = void (*)(void *, const void *);
using TagCtorFn = void (*)(void *);
using TexturePtrAssign = void (*)(void *, void *);
using TexturePtrDtor = void (*)(void *);
using TessellatorBeginFn = void (*)(void *, u32);
using TessellatorDrawTextureFn = void (*)(void *, void *, void *);
using TessellatorEndFn = void (*)(void *, void *, void *, int);
using MeshRenderTexturedFn = void (*)(void *, void *, void *, u32, u32);
using MeshDtorFn = void (*)(void *);
using MinecraftGamePushScreenFn = void (*)(void *, Shared *, int);
using MinecraftGameSchedulePopScreenFn = void (*)(void *, int);
using FontUsesDstColorFn = int (*)(void *);
using ThisFn = void (*)(void *);
using PressFn = void (*)(void *, void *);
using WorldCreatePressFn = void (*)(void *, void *, void *, void *);
using WorldEditPressFn = void (*)(void *, void *);
using XpFn = void (*)(void *, int);
using BlockLookupFn = void *(*)(void *, int);
using ControlAlloc = void *(*)();
using ControlFn = void (*)(void *);
using DamageSourceCtor = void *(*)(void *, int);
using DefFromIdFn = void *(*)(int, int);
using GameAllocWithSelector = void *(*)(u32, void *);
using GetCompoundFn = void *(*)(void *, int);
using GetDimensionFn = void *(*)(void *, int);
using GetInventoryFn = void *(*)(void *);
using GetLevel = void *(*)(void *);
using MinecraftGameGetOptionsFn = void *(*)(void *);
using GetLevelChunkFn = void *(*)(void *, void *);
using GetListFn = void *(*)(void *, void *);
using GetPlayer = void *(*)(void *);
using PacketCtor = void (*)(void *, unsigned char, void *, void *, void *);
using ClientInputHandlerFn = void *(*)(void *);
using GetSuppliesFn = void *(*)(void *);
using EntityDefinitionInitByIdFn = void (*)(void *, int);
using GuiButtonCtor = void *(*)(void *, void *, int, int, int, int, int, const char *, int, int);
using GuiTextCtor = void *(*)(void *, void *, void *, void *, int, int, int, int, int);
using InvGetItemFn = void *(*)(void *, int);
using ItemCountAuxCtorFn = void *(*)(void *, void *, int, int);
using ItemInstanceGetMaxStackFn = int (*)(void *);
using ItemInstanceDtorFn = void (*)(void *);
using FillingContainerAddFn = int (*)(void *, void *, int);
using EntityDropFn = void (*)(void *, void *, int);
using ListCtorFn = void *(*)(void *);
using PlayerCommandOriginCtor = void *(*)(void *, void *);
using SpawnMobFn = void *(*)(void **, void *, void *, void *, const float *, int, int, int);
using StrCtor = void *(*)(void *, const char *, void *);
using StrDtor = void (*)(void *);
using TexturePathStateInit = void *(*)(void *, void *, void *, int);
using TexturePtrCopyCtor = void *(*)(void *, void *);
using TexturePtrCtor = void *(*)(void *);
using WarningScreenCtor = void *(*)(void *, void *, void *, int, int, int);
using WorldSwitchButtonCtor = void *(*)(void *, void *, int, void *, int);
using ScreenCtorFn = void *(*)(void *, void *, void *);
using SpriteCtorFn = void *(*)(void *, void *, int, int, int, int, void *, int, int, int, int);
using TexturePtrDerefFn = void *(*)(void *);
using GamePlaySoundFn = void (*)(void *, u32, float, float);
using ItemInstanceIdFn = int (*)(void *);
using RemoveSlotFn = void (*)(void *, int);
using SubFn = void (*)(void *, int);
using TextWidth = int(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, int, float);
using DrawText = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, float, float, float, const void *, const Color *,
                                                           int, u32);
using NinePatchSetSizeFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, float, float);
using TessellatorVertexUvFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, float, float, float, float, float);
using RuleSetFloatFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, float);
using GamePlaySoundFn2 = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, u32, float, float);
using SoundEnginePlayFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, int, float, float, float, float,
                                                                    float);
using EntityDistanceToVec3Fn = float(__attribute__((pcs("aapcs-vfp"))) *)(void *, const float *);

#include "state.h"

void history_clear();
void history_add(unsigned char type, const char *source, const char *message);
int fail_syntax();
int fail_command(const char *message);
int fail_command_localized(const char *key);
int fail_command_localized_args(const char *key, const char *const *arguments, unsigned argument_count);
int fail_number_too_small(int value, int minimum);
int fail_number_too_big(int value, int maximum);
void result_text(const char *t);
void result_number(const char *prefix, int value);
void *map_find_int(void *map, u32 key);
void entity_name(void *e, char *out, unsigned cap);
float entity_pos(void *e, int axis);
void *item_by_name(const char *name);
void *item_by_id(int id);
void *item_from_arg(const char *name);
void *block_by_name(const char *name);
void *supplies(void *player);
void *inventory_of(void *player);
int send_command_chat(void *player, const char *s_text, const char *message);
void action_message(void *player, const char *message);
int apply_enchant(void *level, void *target, int eid, int lvl);
void *rule_dfs(void *node, const char *name);
void *rules_root(void *rules);
int gamerule_set(void *rules, const char *name, const char *value);
int rule_value_bool(void *rule);
int resolve_block_arg(const char *name, unsigned char *idOut);
int boxes_overlap(const int lo1[3], const int hi1[3], const int lo2[3], const int hi2[3]);
void item_not_found(const char *name);
extern const char command_failed[];
extern const char command_syntax[];

extern const char command_unavailable[];
extern const char command_permission[];
int chat_ui_install_hooks();
int ui_text_style_install_hooks();
int world_settings_ui_install_hooks();
int progress_screen_ui_install_hooks();
int options_ui_install_hooks();
int hand_visibility_install_hook();
int native_command_system_install_hook();
using WeatherBroadcastFn = void (*)(void *, u32, const float *, int, int);
#endif
