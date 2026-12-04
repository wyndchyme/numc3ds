#include "commands/command_origin_vtable.h"
#include "game_views.h"
#include "../../core/seams.h"
#include "../../core/internal.h"
#include "../../core/commands/command_conformance.h"
#include "../../core/commands/command_origin_clone.h"
#include "../../core/commands/native_callbacks.h"
#include "../../core/commands/native_command_context.h"
#include "../../core/commands/native_property_bag.h"
#include "../../core/commands/native_registry.h"
#include "../../core/commands/entity_teleport.h"
#include "../../core/commands/weather_command_service.h"
#include "../../core/commands/command_packets.h"
#include "command_test_runner.h"
#include "../../core/commands/entity_damage_service.h"
#include "../../core/commands/game_mode_service.h"
#include "../../core/hook_manager.h"

enum { EXPECT_FAILURE = 0, EXPECT_SUCCESS = 1, EXPECT_EITHER = 2 };

enum {
    TEST_FIXED = 0,
    TEST_SETBLOCK,
    TEST_FILL,
    TEST_CLONE,
    TEST_TESTFORBLOCK,
    TEST_TESTFORBLOCKS,
    TEST_CLONE_OVERLAP_REPLACE,
    TEST_CLONE_OVERLAP_MASKED,
    TEST_CLONE_OVERLAP_FILTERED,
    TEST_CLONE_OVERLAP_MOVE,
    TEST_CLONE_OVERLAP_FORCE,
    TEST_TESTFORBLOCK_WILDCARD,
    TEST_BLOCK_LAST = TEST_TESTFORBLOCK_WILDCARD,
    TEST_KILL
};

struct CommandTest {
    const char *name;
    const char *line;
    unsigned char expected;
    unsigned char kind;
};

struct CommandFixture {
    void *source;
    int position[4][3];
    const char *block_name;
    unsigned char block;
    unsigned char data;
    int available;
};

struct WorldSnapshot {
    int time;
    int difficulty;
    void *daylight_rule;
    int daylight;
    int raining;
    int thunder;
    int weather_duration;
};

struct PlayerSnapshot {
    float position[3];
    int permission;
    int game_mode;
};

struct CommandTestRun {
    void *player;
    void *level;
    void *game;
    unsigned first;
    unsigned index;
    unsigned last;
    unsigned passed;
    unsigned mismatches;
    int single;
    int active;
    CommandFixture fixture;
};

constinit static CommandTestRun active_run{};
constinit static NuMC3DS_Hook level_tick_hook{};

static const CommandTest command_tests[] = {
    {"help", "/help", EXPECT_SUCCESS, TEST_FIXED},
    {"time add", "/time add 1", EXPECT_SUCCESS, TEST_FIXED},
    {"time query", "/time query daytime", EXPECT_SUCCESS, TEST_FIXED},
    {"time set", "/time set day", EXPECT_SUCCESS, TEST_FIXED},
    {"list", "/list", EXPECT_SUCCESS, TEST_FIXED},
    {"gamemode", "/gamemode survival @p", EXPECT_SUCCESS, TEST_FIXED},
    {"difficulty", "/difficulty normal", EXPECT_SUCCESS, TEST_FIXED},
    {"setworldspawn", "/setworldspawn ~ ~ ~", EXPECT_SUCCESS, TEST_FIXED},
    {"say", "/say numc3ds-test", EXPECT_SUCCESS, TEST_FIXED},
    {"me", "/me numc3ds-test", EXPECT_SUCCESS, TEST_FIXED},
    {"clear", "/clear @p stone 0 0", EXPECT_SUCCESS, TEST_FIXED},
    {"xp", "/xp 0 @p", EXPECT_SUCCESS, TEST_FIXED},
    {"gamerule", "/gamerule doDaylightCycle", EXPECT_SUCCESS, TEST_FIXED},
    {"daylock", "/daylock false", EXPECT_FAILURE, TEST_FIXED},
    {"weather", "/weather clear 1", EXPECT_SUCCESS, TEST_FIXED},
    {"toggledownfall", "/toggledownfall", EXPECT_SUCCESS, TEST_FIXED},
    {"setblock", nullptr, EXPECT_SUCCESS, TEST_SETBLOCK},
    {"fill", nullptr, EXPECT_SUCCESS, TEST_FILL},
    {"clone", nullptr, EXPECT_SUCCESS, TEST_CLONE},
    {"testforblock", nullptr, EXPECT_SUCCESS, TEST_TESTFORBLOCK},
    {"testforblocks", nullptr, EXPECT_SUCCESS, TEST_TESTFORBLOCKS},
    {"locate", "/locate village", EXPECT_EITHER, TEST_FIXED},
    {"give", "/give @p stone 1", EXPECT_SUCCESS, TEST_FIXED},
    {"effect", "/effect @p speed 1", EXPECT_SUCCESS, TEST_FIXED},
    {"enchant", "/enchant @p 0 1", EXPECT_SUCCESS, TEST_FIXED},
    {"tell", "/tell @p numc3ds-test", EXPECT_SUCCESS, TEST_FIXED},
    {"title", "/title @p actionbar numc3ds-test", EXPECT_SUCCESS, TEST_FIXED},
    {"playsound", "/playsound random.click @p", EXPECT_SUCCESS, TEST_FIXED},
    {"testfor", "/testfor @p", EXPECT_SUCCESS, TEST_FIXED},
    {"summon", "/summon pig ~4 ~ ~", EXPECT_SUCCESS, TEST_FIXED},
    {"spawnpoint", "/spawnpoint @p", EXPECT_SUCCESS, TEST_FIXED},
    {"op", "/op @p", EXPECT_SUCCESS, TEST_FIXED},
    {"deop", "/deop @p", EXPECT_SUCCESS, TEST_FIXED},
    {"execute", "/execute @p ~ ~ ~ time query daytime", EXPECT_SUCCESS, TEST_FIXED},
    {"stopsound", "/stopsound @p", EXPECT_SUCCESS, TEST_FIXED},
    {"replaceitem", "/replaceitem entity @p slot.hotbar 0 stone 1", EXPECT_SUCCESS, TEST_FIXED},
    {"tp", "/tp @p @p", EXPECT_SUCCESS, TEST_FIXED},
    {"teleport", "/teleport @p @p", EXPECT_SUCCESS, TEST_FIXED},
    {"alwaysday", "/alwaysday false", EXPECT_FAILURE, TEST_FIXED},
    {"w", "/w @p numc3ds-alias-w", EXPECT_SUCCESS, TEST_FIXED},
    {"msg", "/msg @p numc3ds-alias-msg", EXPECT_SUCCESS, TEST_FIXED},
    {"gamemode_all", "/gamemode survival @a", EXPECT_SUCCESS, TEST_FIXED},
    {"clear_all", "/clear @a stone 0 0", EXPECT_SUCCESS, TEST_FIXED},
    {"tp_all", "/tp @a ~ ~ ~", EXPECT_SUCCESS, TEST_FIXED},
    {"clone_overlap_replace", nullptr, EXPECT_FAILURE, TEST_CLONE_OVERLAP_REPLACE},
    {"clone_overlap_masked", nullptr, EXPECT_SUCCESS, TEST_CLONE_OVERLAP_MASKED},
    {"clone_overlap_filtered", nullptr, EXPECT_SUCCESS, TEST_CLONE_OVERLAP_FILTERED},
    {"clone_overlap_move", nullptr, EXPECT_SUCCESS, TEST_CLONE_OVERLAP_MOVE},
    {"clone_overlap_force", nullptr, EXPECT_SUCCESS, TEST_CLONE_OVERLAP_FORCE},
    {"testforblock_wildcard", nullptr, EXPECT_SUCCESS, TEST_TESTFORBLOCK_WILDCARD},
    {"kill", "/kill @p", EXPECT_SUCCESS, TEST_KILL},
};

static void log_text(const char *prefix, const char *text) {
    char line[MAX_TEXT + 1];
    unsigned length = 0;
    line[0] = 0;
    append(line, sizeof(line), &length, prefix);
    append(line, sizeof(line), &length, text ? text : "");
    s->host.debug_string(line, length);
}

static void test_log(unsigned index, const char *state, const CommandTest *test, const char *line) {
    char output[MAX_TEXT + 1];
    unsigned length = 0;
    output[0] = 0;
    append(output, sizeof(output), &length, "[cmdtest ");
    append_int(output, sizeof(output), &length, static_cast<int>(index));
    append(output, sizeof(output), &length, "] ");
    append(output, sizeof(output), &length, state);
    append(output, sizeof(output), &length, " ");
    append(output, sizeof(output), &length, test->name);
    append(output, sizeof(output), &length, " :: ");
    append(output, sizeof(output), &length, line);
    s->host.debug_string(output, length);
}

static int fixture_find(CommandFixture *fixture, void *player, void *, const NativeCommandContext *context) {
    int dx, dy, dz, index, base[3];
    zero(fixture, sizeof(*fixture));
    fixture->source = native_command_context_block_source();
    fixture->block_name = "wool";
    fixture->data = 3;
    if (!fixture->source || !resolve_block_arg("wool", &fixture->block)) {
        return 0;
    }
    void **vtable = context && context->origin ? *static_cast<void ***>(context->origin) : nullptr;
    if (vtable && vtable[COMMAND_ORIGIN_VTBL_BLOCK_POSITION]) {
        reinterpret_cast<void (*)(int *, void *)>(vtable[COMMAND_ORIGIN_VTBL_BLOCK_POSITION])(base, context->origin);
    } else {
        for (index = 0; index < 3; index++) {
            base[index] = fast_floor(entity_pos(player, index));
        }
    }
    for (dy = 3; dy <= 12; dy++) {
        for (dx = 4; dx <= 20; dx++) {
            for (dz = -4; dz <= 4; dz++) {
                int clear = 1;
                for (index = 0; index < 4; index++) {
                    fixture->position[index][0] = base[0] + dx + index;
                    fixture->position[index][1] = base[1] + dy;
                    fixture->position[index][2] = base[2] + dz;
                    if (fixture->position[index][1] < 1 || fixture->position[index][1] > 254 ||
                        command_block_read_id(fixture->source, fixture->position[index]) != 0) {
                        clear = 0;
                    }
                }
                if (clear) {
                    fixture->available = 1;
                    return 1;
                }
            }
        }
    }
    return 0;
}

static void fixture_clear(CommandFixture *fixture) {
    if (!fixture->available) {
        return;
    }
    for (int index = 0; index < 4; index++) {
        command_block_set(fixture->source, fixture->position[index], 0, 0);
    }
}

static void fixture_prepare(CommandFixture *fixture, unsigned kind) {
    fixture_clear(fixture);
    if (kind == TEST_CLONE || kind == TEST_TESTFORBLOCK || kind == TEST_TESTFORBLOCKS ||
        (kind >= TEST_CLONE_OVERLAP_REPLACE && kind <= TEST_BLOCK_LAST)) {
        command_block_set(fixture->source, fixture->position[0], fixture->block, fixture->data);
    }
    if (kind == TEST_CLONE || kind == TEST_TESTFORBLOCKS ||
        (kind >= TEST_CLONE_OVERLAP_REPLACE && kind <= TEST_CLONE_OVERLAP_FORCE)) {
        command_block_set(fixture->source, fixture->position[1], fixture->block, fixture->data);
    }
    if (kind == TEST_TESTFORBLOCKS) {
        command_block_set(fixture->source, fixture->position[2], fixture->block, fixture->data);
        command_block_set(fixture->source, fixture->position[3], fixture->block, fixture->data);
    }
}

static void append_fixture_position(char *line, unsigned capacity, unsigned *length, const CommandFixture *fixture,
                                    int index) {
    append_int(line, capacity, length, fixture->position[index][0]);
    append(line, capacity, length, " ");
    append_int(line, capacity, length, fixture->position[index][1]);
    append(line, capacity, length, " ");
    append_int(line, capacity, length, fixture->position[index][2]);
}

static void append_fixture_block(char *line, unsigned capacity, unsigned *length, const CommandFixture *fixture) {
    append(line, capacity, length, " ");
    append(line, capacity, length, fixture->block_name);
    append(line, capacity, length, " ");
    append_int(line, capacity, length, fixture->data);
}

static int build_line(const CommandTest *test, const CommandFixture *fixture, char *line, unsigned capacity) {
    unsigned length = 0;
    line[0] = 0;
    if (test->kind == TEST_FIXED) {
        copy_text(line, test->line, MAX_TEXT);
        return 1;
    }
    if (test->kind == TEST_KILL) {
        copy_text(line, "/kill @p", MAX_TEXT);
        return 1;
    }
    if (!fixture->available) {
        return 0;
    }
    if (test->kind == TEST_SETBLOCK) {
        append(line, capacity, &length, "/setblock ");
        append_fixture_position(line, capacity, &length, fixture, 0);
        append_fixture_block(line, capacity, &length, fixture);
    } else if (test->kind == TEST_FILL) {
        append(line, capacity, &length, "/fill ");
        append_fixture_position(line, capacity, &length, fixture, 0);
        append(line, capacity, &length, " ");
        append_fixture_position(line, capacity, &length, fixture, 1);
        append_fixture_block(line, capacity, &length, fixture);
    } else if (test->kind == TEST_CLONE ||
               (test->kind >= TEST_CLONE_OVERLAP_REPLACE && test->kind <= TEST_CLONE_OVERLAP_FORCE)) {
        append(line, capacity, &length, "/clone ");
        append_fixture_position(line, capacity, &length, fixture, 0);
        append(line, capacity, &length, " ");
        append_fixture_position(line, capacity, &length, fixture, 1);
        append(line, capacity, &length, " ");
        append_fixture_position(line, capacity, &length, fixture, test->kind == TEST_CLONE ? 2 : 1);
        if (test->kind == TEST_CLONE_OVERLAP_MASKED) {
            append(line, capacity, &length, " masked normal");
        } else if (test->kind == TEST_CLONE_OVERLAP_FILTERED) {
            append(line, capacity, &length, " filtered normal");
            append_fixture_block(line, capacity, &length, fixture);
        } else if (test->kind == TEST_CLONE_OVERLAP_MOVE) {
            append(line, capacity, &length, " masked move");
        } else if (test->kind == TEST_CLONE_OVERLAP_FORCE) {
            append(line, capacity, &length, " replace force");
        }
    } else if (test->kind == TEST_TESTFORBLOCK || test->kind == TEST_TESTFORBLOCK_WILDCARD) {
        append(line, capacity, &length, "/testforblock ");
        append_fixture_position(line, capacity, &length, fixture, 0);
        if (test->kind == TEST_TESTFORBLOCK_WILDCARD) {
            append(line, capacity, &length, " ");
            append(line, capacity, &length, fixture->block_name);
            append(line, capacity, &length, " -1");
        } else {
            append_fixture_block(line, capacity, &length, fixture);
        }
    } else if (test->kind == TEST_TESTFORBLOCKS) {
        append(line, capacity, &length, "/testforblocks ");
        append_fixture_position(line, capacity, &length, fixture, 0);
        append(line, capacity, &length, " ");
        append_fixture_position(line, capacity, &length, fixture, 1);
        append(line, capacity, &length, " ");
        append_fixture_position(line, capacity, &length, fixture, 2);
    } else {
        return 0;
    }
    return 1;
}

static int fixture_matches(const CommandFixture *fixture, unsigned kind) {
    unsigned char expected[4] = {0, 0, 0, 0};
    unsigned char expected_data[4] = {0, 0, 0, 0};
    if (kind == TEST_SETBLOCK || kind == TEST_FILL || kind == TEST_CLONE || kind == TEST_TESTFORBLOCK ||
        kind == TEST_TESTFORBLOCKS) {
        expected[0] = fixture->block;
        expected_data[0] = fixture->data;
    }
    if (kind == TEST_FILL || kind == TEST_CLONE || kind == TEST_TESTFORBLOCKS) {
        expected[1] = fixture->block;
        expected_data[1] = fixture->data;
    }
    if (kind == TEST_CLONE || kind == TEST_TESTFORBLOCKS) {
        expected[2] = fixture->block;
        expected[3] = fixture->block;
        expected_data[2] = fixture->data;
        expected_data[3] = fixture->data;
    }
    if (kind >= TEST_CLONE_OVERLAP_REPLACE && kind <= TEST_BLOCK_LAST) {
        expected[0] = fixture->block;
        expected_data[0] = fixture->data;
        if (kind != TEST_TESTFORBLOCK_WILDCARD) {
            expected[1] = fixture->block;
            expected_data[1] = fixture->data;
            if (kind != TEST_CLONE_OVERLAP_REPLACE) {
                expected[2] = fixture->block;
                expected_data[2] = fixture->data;
            }
            if (kind == TEST_CLONE_OVERLAP_MOVE) {
                expected[0] = 0;
                expected_data[0] = 0;
            }
        }
    }
    for (int index = 0; index < 4; index++) {
        unsigned char actual = command_block_read_id(fixture->source, fixture->position[index]);
        unsigned char actual_data = command_block_read_data(fixture->source, fixture->position[index]);
        if (actual != expected[index] || actual_data != expected_data[index]) {
            char output[MAX_TEXT + 1];
            unsigned length = 0;
            output[0] = 0;
            append(output, sizeof(output), &length, "[cmdtest] block[");
            append_int(output, sizeof(output), &length, index);
            append(output, sizeof(output), &length, "] at ");
            append_int(output, sizeof(output), &length, fixture->position[index][0]);
            append(output, sizeof(output), &length, ",");
            append_int(output, sizeof(output), &length, fixture->position[index][1]);
            append(output, sizeof(output), &length, ",");
            append_int(output, sizeof(output), &length, fixture->position[index][2]);
            append(output, sizeof(output), &length, " expected=");
            append_int(output, sizeof(output), &length, expected[index]);
            append(output, sizeof(output), &length, ":");
            append_int(output, sizeof(output), &length, expected_data[index]);
            append(output, sizeof(output), &length, " actual=");
            append_int(output, sizeof(output), &length, actual);
            append(output, sizeof(output), &length, ":");
            append_int(output, sizeof(output), &length, actual_data);
            s->host.debug_string(output, length);
            return 0;
        }
    }
    return 1;
}

static void snapshot_world(WorldSnapshot *snapshot, void *level) {
    void *rules = reinterpret_cast<void *(*)(void *)>(SEAM_Level_getGameRules)(level);
    snapshot->time = reinterpret_cast<LevelGetInt>(SEAM_Level_getTime)(level);
    snapshot->difficulty = reinterpret_cast<LevelGetInt>(SEAM_Level_getDifficulty)(level);
    snapshot->daylight_rule = rules ? rule_dfs(rules_root(rules), "dodaylightcycle") : nullptr;
    snapshot->daylight = snapshot->daylight_rule ? rule_value_bool(snapshot->daylight_rule) : 0;
    snapshot->raining =
        *reinterpret_cast<const float *>(static_cast<const u8 *>(level) + SEAM_Level_liveRainLevel) > 0.0f;
    snapshot->thunder =
        *reinterpret_cast<const float *>(static_cast<const u8 *>(level) + SEAM_Level_liveLightningLevel) > 0.0f;
    snapshot->weather_duration =
        *reinterpret_cast<const int *>(static_cast<const u8 *>(level) + SEAM_Level_liveRainTime);
}

static void restore_world(const WorldSnapshot *snapshot, void *level, void *game) {
    void *options = reinterpret_cast<MinecraftGameGetOptionsFn>(SEAM_MinecraftGame_getOptions)(game);
    void **vtable = *static_cast<void ***>(level);
    if (reinterpret_cast<LevelGetInt>(SEAM_Level_getTime)(level) != snapshot->time) {
        reinterpret_cast<LevelSetInt>(SEAM_Level_setTime)(level, snapshot->time);
        command_packet_broadcast_time(level, snapshot->time);
    }
    if (reinterpret_cast<LevelGetInt>(SEAM_Level_getDifficulty)(level) != snapshot->difficulty) {
        if (vtable) {
            reinterpret_cast<LevelSetInt>(vtable[SEAM_Level_setDifficultyVtableOffset / 4])(level,
                                                                                            snapshot->difficulty);
        }
        if (options) {
            reinterpret_cast<OptionsSetIntFn>(SEAM_Options_setInt)(
                options, reinterpret_cast<const void *>(SEAM_Options_difficulty), snapshot->difficulty);
        }
    }
    if (snapshot->daylight_rule && rule_value_bool(snapshot->daylight_rule) != snapshot->daylight) {
        reinterpret_cast<RuleSetBoolFn>(SEAM_GameRule_setBool)(snapshot->daylight_rule, snapshot->daylight);
    }
    if ((*reinterpret_cast<const float *>(static_cast<const u8 *>(level) + SEAM_Level_liveRainLevel) > 0.0f) !=
            snapshot->raining ||
        (*reinterpret_cast<const float *>(static_cast<const u8 *>(level) + SEAM_Level_liveLightningLevel) > 0.0f) !=
            snapshot->thunder ||
        *reinterpret_cast<const int *>(static_cast<const u8 *>(level) + SEAM_Level_liveRainTime) !=
            snapshot->weather_duration) {
        command_weather_apply(level, active_run.fixture.source, snapshot->raining, snapshot->thunder,
                              snapshot->weather_duration);
    }
}

static void snapshot_player(PlayerSnapshot *snapshot, void *player) {
    for (unsigned index = 0; index < 3; index++) {
        snapshot->position[index] = entity_pos(player, index);
    }
    snapshot->permission = reinterpret_cast<GetPermissionsLevel>(SEAM_Player_getPermissionsLevel)(player);
    snapshot->game_mode = static_cast<PlayerView *>(player)->game_mode;
}

static void restore_player(const PlayerSnapshot *snapshot, void *player) {
    if (static_cast<PlayerView *>(player)->game_mode != snapshot->game_mode) {
        command_game_mode_apply(player, snapshot->game_mode);
    }
    if (reinterpret_cast<GetPermissionsLevel>(SEAM_Player_getPermissionsLevel)(player) != snapshot->permission) {
        reinterpret_cast<SetPermissionsLevel>(SEAM_Player_setPermissionsLevel)(player, snapshot->permission);
    }
    if (entity_pos(player, 0) != snapshot->position[0] || entity_pos(player, 1) != snapshot->position[1] ||
        entity_pos(player, 2) != snapshot->position[2]) {
        native_entity_teleport(player, snapshot->position);
    }
}

static int run_test(unsigned index, const CommandTest *test, CommandFixture *fixture, void *player, void *game) {
    char line[MAX_TEXT + 1];
    int side_effect_match = 1;
    if (test->kind >= TEST_SETBLOCK && test->kind <= TEST_BLOCK_LAST) {
        fixture_prepare(fixture, test->kind);
    }
    if (!build_line(test, fixture, line, sizeof(line))) {
        test_log(index, "MISMATCH fixture-unavailable", test, "<none>");
        active_run.mismatches++;
        {
            char diag[MAX_TEXT + 1];
            unsigned dlen = 0;
            diag[0] = 0;
            append(diag, sizeof(diag), &dlen, test->name);
            append(diag, sizeof(diag), &dlen, ": - FAIL; ");
            append_int(diag, sizeof(diag), &dlen, static_cast<int>(active_run.passed));
            append(diag, sizeof(diag), &dlen, "/");
            append_int(diag, sizeof(diag), &dlen, static_cast<int>(index + 1 - active_run.first));
            history_add(0, "", diag);
        }
        return 1;
    }
    test_log(index, "RUN", test, line);
    native_command_trace_begin();
    command_conformance_capture_begin();
    auto player_origin = native_command_origin_for_entity(player);
    NativeOwnedString command(line);
    void *origin = player_origin.release();
    const bool actual = origin && native_command_execute_request(game, &origin, command.get());
    player_origin.reset(origin);
    command_conformance_capture_end();
    const char *trace = native_command_trace_end();
    int result_match = test->expected == EXPECT_EITHER || actual == static_cast<int>(test->expected);
    if (test->kind >= TEST_SETBLOCK && test->kind <= TEST_BLOCK_LAST) {
        side_effect_match = fixture_matches(fixture, test->kind);
    }
    if (actual && test->kind == TEST_KILL) {
        side_effect_match = !command_entity_is_alive(player);
    }
    int pass = result_match && side_effect_match;
    if (pass) {
        active_run.passed++;
        test_log(index, "PASS", test, line);
    } else {
        char mismatch[96];
        unsigned length = 0;
        active_run.mismatches++;
        mismatch[0] = 0;
        append(mismatch, sizeof(mismatch), &length, "[cmdtest] MISMATCH expected=");
        append(mismatch, sizeof(mismatch), &length,
               test->expected == EXPECT_SUCCESS   ? "success"
               : test->expected == EXPECT_FAILURE ? "failure"
                                                  : "success-or-failure");
        append(mismatch, sizeof(mismatch), &length, " actual=");
        append(mismatch, sizeof(mismatch), &length, actual ? "success" : "failure");
        if (!side_effect_match) {
            append(mismatch, sizeof(mismatch), &length, " side-effect-mismatch");
        }
        log_text(mismatch, "");
    }
    for (unsigned int output_index = 0; output_index < command_conformance_capture_count(); output_index++) {
        log_text("[cmdtest] actual-output: ", command_conformance_capture_message(output_index));
    }
    {
        char diag[MAX_TEXT + 1];
        unsigned dlen = 0;
        diag[0] = 0;
        append(diag, sizeof(diag), &dlen, test->name);
        append(diag, sizeof(diag), &dlen, ": ");
        append(diag, sizeof(diag), &dlen, trace && trace[0] ? trace : "-");
        append(diag, sizeof(diag), &dlen, pass ? " PASS; " : " FAIL; ");
        append_int(diag, sizeof(diag), &dlen, static_cast<int>(active_run.passed));
        append(diag, sizeof(diag), &dlen, "/");
        append_int(diag, sizeof(diag), &dlen, static_cast<int>(index + 1 - active_run.first));
        history_add(0, "", diag);
    }
    if (test->kind >= TEST_SETBLOCK && test->kind <= TEST_BLOCK_LAST) {
        fixture_clear(fixture);
    }
    return pass ? 0 : 1;
}

int cmd_testall(void *player, void *level, void *game, const char *args) {
    const NativeCommandContext *context = native_command_context_current();
    unsigned first = 0;
    unsigned last = sizeof(command_tests) / sizeof(command_tests[0]);
    int single = 0;
    if (active_run.active) {
        return fail_command("Command conformance is already running");
    }
    int requested;
    if (context && native_bag_get_int(context->input_bag, "index", &requested)) {
        if (requested < 0 || static_cast<unsigned>(requested) >= last) {
            return fail_syntax();
        }
        first = static_cast<unsigned>(requested);
        last = first + 1;
        single = 1;
    } else if (*spaces(args)) {
        if (!integer(&args, &requested) || *spaces(args) || requested < 0 || static_cast<unsigned>(requested) >= last) {
            return fail_syntax();
        }
        first = static_cast<unsigned>(requested);
        last = first + 1;
        single = 1;
    }
    zero(&active_run, sizeof(active_run));
    active_run.player = player;
    active_run.level = level;
    active_run.game = game;
    active_run.first = first;
    active_run.index = first;
    active_run.last = last;
    active_run.passed = 0;
    active_run.mismatches = 0;
    active_run.single = single;
    active_run.active = 1;
    fixture_find(&active_run.fixture, player, level, context);
    result_text("Command conformance scheduled");
    return 1;
}

void command_testall_tick() {
    WorldSnapshot snapshot;
    PlayerSnapshot player_snapshot;
    char summary[MAX_TEXT + 1];
    unsigned length = 0;
    if (!active_run.active) {
        return;
    }
    if (active_run.index >= active_run.last) {
        fixture_clear(&active_run.fixture);
        summary[0] = 0;
        append(summary, sizeof(summary), &length, "Conformance complete: ");
        append_int(summary, sizeof(summary), &length, static_cast<int>(active_run.passed));
        append(summary, sizeof(summary), &length, "/");
        append_int(summary, sizeof(summary), &length, static_cast<int>(active_run.last - active_run.first));
        append(summary, sizeof(summary), &length, " passed (");
        append_int(summary, sizeof(summary), &length, static_cast<int>(active_run.mismatches));
        append(summary, sizeof(summary), &length, " mismatches)");
        active_run.active = 0;
        result_text(summary);
        return;
    }
    const CommandTest *test = &command_tests[active_run.index];
    snapshot_world(&snapshot, active_run.level);
    if (test->kind != TEST_KILL) {
        snapshot_player(&player_snapshot, active_run.player);
    }
    run_test(active_run.index, test, &active_run.fixture, active_run.player, active_run.game);
    restore_world(&snapshot, active_run.level, active_run.game);
    if (test->kind != TEST_KILL) {
        restore_player(&player_snapshot, active_run.player);
    } else {
        active_run.player = nullptr;
    }
    active_run.index++;
}

void command_testall_reset() {
    zero(&active_run, sizeof(active_run));
}

static void on_level_tick(void *level) {
    reinterpret_cast<void (*)(void *)>(level_tick_hook.trampoline)(level);
    /* run after simulation, away from HUD tessellation and GPU submission
       a local session ticks both client and server levels: use the origin's
       level so a test executes once, against its original world */
    if (active_run.active && active_run.level == level) {
        command_testall_tick();
    }
}

int command_test_runner_install_hook() {
    return hook_install_pair(&level_tick_hook, SEAM_Level_tick, on_level_tick, 0xE92D47F0u, 0xE24DD028u);
}
