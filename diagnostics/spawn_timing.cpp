#include "spawn_timing.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/seams.h"
#include "../core/util/string_util.h"
#include "../core/network/platform/network_clock.h"

/* CMobFactory::tick corresponds to MCPE 1.1.5 Spawner::tick(Player&), it recounts nearby mobs before each
   cluster attempt down a random column, SD logging times each call, a same recount matches the preceding
   counts in that mob tick */

enum {
    TICKS_PER_MS = 268112,
    REPORT_INTERVAL_TICKS = 268111856u, /* one second */
    LINE_CAPACITY = 400,
    COUNTS_FIRST_WORD = 0x08 / 4,
    COUNTS_WORDS = 10,
    TYPE_TREE = 0x4C, /* std::map header, Nodes keep their count at +0x14 */
    NODE_PARENT = 0x04,
    NODE_LEFT = 0x08,
    NODE_RIGHT = 0x0C,
    NODE_COUNT = 0x14
};

struct SpawnCost {
    u32 ticks, calls, max_ticks;
};

constinit static NuMC3DS_Hook tick_hook{}, count_hook{}, cluster_hook{};
constinit static SpawnCost ticks_cost{}, count_cost{}, cluster_cost{};
constinit static u32 same_counts{}, floors_max{}, last_report{};
constinit static int in_tick{}, have_previous{};
constinit static u32 previous_hash{};
constinit static u32 floors_this_tick{};

static u32 now() {
    return network_clock_ticks();
}

static void add(SpawnCost *cost, u32 started) {
    u32 elapsed = now() - started;
    cost->ticks += elapsed;
    cost->calls++;
    if (elapsed > cost->max_ticks) {
        cost->max_ticks = elapsed;
    }
}

/* libstdc++ _Rb_tree_increment, as countNearbyMobs walks the type map */
static const unsigned char *next_node(const unsigned char *node) {
    const unsigned char *right = *reinterpret_cast<const unsigned char *const *>(node + NODE_RIGHT);
    if (right) {
        node = right;
        while (*reinterpret_cast<const unsigned char *const *>(node + NODE_LEFT)) {
            node = *reinterpret_cast<const unsigned char *const *>(node + NODE_LEFT);
        }
        return node;
    }
    const unsigned char *parent = *reinterpret_cast<const unsigned char *const *>(node + NODE_PARENT);
    while (node == *reinterpret_cast<const unsigned char *const *>(parent + NODE_RIGHT)) {
        node = parent;
        parent = *reinterpret_cast<const unsigned char *const *>(node + NODE_PARENT);
    }
    return *reinterpret_cast<const unsigned char *const *>(node + NODE_RIGHT) != parent ? parent : node;
}

static u32 count_hash(const unsigned char *factory) {
    const u32 *words = reinterpret_cast<const u32 *>(factory);
    u32 hash = 2166136261u;
    for (unsigned i = 0; i < COUNTS_WORDS; i++) {
        hash = (hash ^ words[COUNTS_FIRST_WORD + i]) * 16777619u;
    }
    const unsigned char *header = *reinterpret_cast<const unsigned char *const *>(factory + TYPE_TREE);
    for (const unsigned char *node = *reinterpret_cast<const unsigned char *const *>(header + NODE_LEFT);
         node != header; node = next_node(node)) {
        hash = (hash ^ *reinterpret_cast<const u32 *>(node + NODE_COUNT)) * 16777619u;
    }
    return hash;
}

static void field(char *line, unsigned *length, const char *name, u32 value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, static_cast<int>(value));
}

static u32 to_us(u32 ticks) {
    return static_cast<u32>(static_cast<unsigned long long>(ticks) * 1000u / TICKS_PER_MS);
}

static void cost_fields(char *line, unsigned *length, const char *name, SpawnCost *cost) {
    append(line, LINE_CAPACITY, length, " ");
    append(line, LINE_CAPACITY, length, name);
    field(line, length, "-us=", to_us(cost->ticks));
    append(line, LINE_CAPACITY, length, " ");
    append(line, LINE_CAPACITY, length, name);
    field(line, length, "-calls=", cost->calls);
    append(line, LINE_CAPACITY, length, " ");
    append(line, LINE_CAPACITY, length, name);
    field(line, length, "-max-us=", to_us(cost->max_ticks));
    cost->ticks = cost->calls = cost->max_ticks = 0;
}

static void report() {
    u32 at = now();
    if (at - last_report < REPORT_INTERVAL_TICKS || !ticks_cost.calls) {
        return;
    }
    last_report = at;
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS spawn-cost");
    cost_fields(line, &length, "tick", &ticks_cost);
    cost_fields(line, &length, "count", &count_cost);
    cost_fields(line, &length, "cluster", &cluster_cost);
    field(line, &length, " count-same=", same_counts);
    field(line, &length, " floors-max=", floors_max);
    append(line, sizeof(line), &length, "\n");
    same_counts = floors_max = 0;
    s->host.debug_string(line, length);
}

using TickFn = int (*)(void *, void *);
using CountFn = void (*)(void *, void *);
using ClusterFn = void (*)(void *, void *, void *, int, int);

static int tick(void *factory, void *player) {
    if (!sd_logger_enabled() || in_tick) {
        return (reinterpret_cast<TickFn>(tick_hook.trampoline))(factory, player);
    }
    in_tick = 1;
    have_previous = 0;
    floors_this_tick = 0;
    u32 started = now();
    int result = reinterpret_cast<TickFn>(tick_hook.trampoline)(factory, player);
    add(&ticks_cost, started);
    if (floors_this_tick > floors_max) {
        floors_max = floors_this_tick;
    }
    in_tick = 0;
    report();
    return result;
}

static void count(void *factory, void *player) {
    if (!in_tick) {
        reinterpret_cast<CountFn>(count_hook.trampoline)(factory, player);
        return;
    }
    u32 started = now();
    reinterpret_cast<CountFn>(count_hook.trampoline)(factory, player);
    add(&count_cost, started);
    u32 hash = count_hash(static_cast<const unsigned char *>(factory));
    if (have_previous && hash == previous_hash) {
        same_counts++;
    }
    previous_hash = hash;
    have_previous = 1;
}

static void cluster(void *factory, void *player, void *position, int first, int extra) {
    if (!in_tick) {
        reinterpret_cast<ClusterFn>(cluster_hook.trampoline)(factory, player, position, first, extra);
        return;
    }
    floors_this_tick++;
    u32 started = now();
    reinterpret_cast<ClusterFn>(cluster_hook.trampoline)(factory, player, position, first, extra);
    add(&cluster_cost, started);
}

int spawn_timing_install() {
    int result = hook_install_pair(&tick_hook, SEAM_MobFactory_tick, tick, 0xE92D4FF0u, 0xE1A04001u);
    if (result) {
        return result;
    }
    result = hook_install_pair(&count_hook, SEAM_MobFactory_countNearbyMobs, count, 0xE92D4FF3u, 0xE24DD03Cu);
    if (result) {
        return result;
    }
    return hook_install_pair(&cluster_hook, SEAM_MobFactory_spawnMobsNearPlayer, cluster, 0xE92D4FF0u, 0xE1A04000u);
}
