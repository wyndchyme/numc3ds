#ifndef NUMC3DS_INTERNAL_H
#define NUMC3DS_INTERNAL_H
#include "rt.h"
#include "util/string_util.h"
#include "util/math_util.h"
#include "commands/command_error_service.h"
#include "world/world_block_service.h"
#include "world/gamerule_service.h"
#include "world/weather_service.h"
#include "item/item_registry_service.h"
#include "entity/selector_service.h"
#include "commands/block_mutation_service.h"

using CmdFn = int (*)(void *player, void *level, void *game, const char *args);

extern int cmd_time(void *, void *, void *, const char *);
extern int cmd_gamemode(void *, void *, void *, const char *);
extern int cmd_tp(void *, void *, void *, const char *);
extern int cmd_kill(void *, void *, void *, const char *);
extern int cmd_difficulty(void *, void *, void *, const char *);
extern int cmd_setworldspawn(void *, void *, void *, const char *);
extern int cmd_say(void *, void *, void *, const char *);
extern int cmd_me(void *, void *, void *, const char *);
extern int cmd_list(void *, void *, void *, const char *);
extern int cmd_listd(void *, void *, void *, const char *);
extern int cmd_give(void *, void *, void *, const char *);
extern int cmd_clear(void *, void *, void *, const char *);
extern int cmd_effect(void *, void *, void *, const char *);
extern int cmd_enchant(void *, void *, void *, const char *);
extern int cmd_xp(void *, void *, void *, const char *);
extern int cmd_gamerule(void *, void *, void *, const char *);
extern int cmd_daylock(void *, void *, void *, const char *);
extern int cmd_tell(void *, void *, void *, const char *);
extern int cmd_title(void *, void *, void *, const char *);
extern int cmd_playsound(void *, void *, void *, const char *);
extern int cmd_testfor(void *, void *, void *, const char *);
extern int cmd_summon(void *, void *, void *, const char *);
extern int cmd_spawnpoint(void *, void *, void *, const char *);
extern int cmd_op(void *, void *, void *, const char *);
extern int cmd_deop(void *, void *, void *, const char *);
extern int cmd_weather(void *, void *, void *, const char *);
extern int cmd_toggledownfall(void *, void *, void *, const char *);
extern int cmd_setmaxplayers(void *, void *, void *, const char *);
extern int cmd_transferserver(void *, void *, void *, const char *);
extern int cmd_setblock(void *, void *, void *, const char *);
extern int cmd_fill(void *, void *, void *, const char *);
extern int cmd_clone(void *, void *, void *, const char *);
extern int cmd_testforblock(void *, void *, void *, const char *);
extern int cmd_testforblocks(void *, void *, void *, const char *);
extern int cmd_spreadplayers(void *, void *, void *, const char *);
extern int cmd_execute(void *, void *, void *, const char *);
extern int cmd_locate(void *, void *, void *, const char *);
extern int cmd_stopsound(void *, void *, void *, const char *);
extern int cmd_replaceitem(void *, void *, void *, const char *);
extern int cmd_testall(void *, void *, void *, const char *);
extern int cmd_wgen(void *, void *, void *, const char *);

extern float entity_pos(void *e, int axis);
enum {
    ENCHANT_APPLY_INTERNAL = -1,
    ENCHANT_APPLY_NO_ITEM = 0,
    ENCHANT_APPLY_SUCCESS = 1,
    ENCHANT_APPLY_CANT_ENCHANT = 2,
    ENCHANT_APPLY_CANT_COMBINE = 3
};
extern int enchant_max_level(int eid);
extern int apply_enchant(void *level, void *target, int eid, int lvl);
extern int boxes_overlap(const int lo1[3], const int hi1[3], const int lo2[3], const int hi2[3]);
extern int fail_syntax();
extern int gamerule_query_one(void *rules, const char *name);
extern int gamerule_set(void *rules, const char *name, const char *value);
extern int resolve_block_arg(const char *name, unsigned char *idOut);
extern int rule_value_bool(void *rule);
extern int send_command_chat(void *player, const char *source_text, const char *message);
extern unsigned command_resolve_targets(void *executor, void *level, void *game, const char *token, void **out,
                                        unsigned max);
extern void *block_by_name(const char *name);
extern void *inventory_of(void *player);
extern void *item_by_id(int id);
extern void *item_by_name(const char *name);
extern void *item_from_arg(const char *name);
extern void *map_find_int(void *map, u32 key);
extern void *rules_root(void *rules);
extern void *supplies(void *player);
extern void action_message(void *player, const char *message);
extern void entity_name(void *e, char *out, unsigned cap);
extern void item_not_found(const char *name);
extern void result_number(const char *prefix, int value);
extern void result_text(const char *t);

extern void *rule_dfs(void *node, const char *name);
extern void rule_print(char *out, unsigned capacity, unsigned *len, void *rule);
extern void rule_walk(void *node, char *out, unsigned capacity, unsigned *len);
#endif
