#include "client_update_cost.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/seams.h"
#include "../core/util/string_util.h"
#include "../core/network/platform/network_clock.h"
#include "../core/network/protocol/incoming_packet_budget.h"

/* splits the main thread client update into big chunks, once a sec w/ SD logging on:
   "NuMC3DS client-cost frames=<n> update-us=<total> packets-us=<incoming packet handling> level-us=<Level::tick,
   entities included> hud-us=<HUD screen tick>". hooks sit on top of the existing ones */

enum : u32 {
    TICKS_PER_MS = 268112,
    REPORT_INTERVAL_TICKS = 268111856u, /* one second */
    LINE_CAPACITY = 480,
};

struct Cost {
    u32 ticks, calls;
};

constinit static NuMC3DS_Hook update_hook{}, packets_hook{}, level_hook{}, hud_hook{};
constinit static NuMC3DS_Hook world_hook{}, post_hook{}, normal_hook{}, move_hook{};
constinit static Cost update_cost{}, packets_cost{}, level_cost{}, hud_cost{};
/* inside Player::tickWorld: the chunk loop, then the player's own entity tick (post tick -> normalTick -> move) */
constinit static Cost world_cost{}, post_cost{}, normal_cost{}, move_cost{};
constinit static int in_world_tick{};
constinit static NuMC3DS_Hook chunks_hook{}, material_hook{}, block_id_hook{}, aabbs_hook{};
constinit static Cost material_cost{};
constinit static u32 block_id_calls{};
/* BlockSource::fetchAABBs reads stack arguments, so its timer is a stack-neutral assembly wrapper (main thread only,
   the function is not re-entered) */
extern "C" {
constinit u32 aabbs_ticks{}, aabbs_calls{}, aabbs_started{}, aabbs_saved[5]{}, aabbs_trampoline{}, aabbs_in_local{};
}
constinit static Cost chunks_cost{};
/* the local player's whole tick (LocalPlayer vtable +0x494) and the calls it makes after tickWorld */
constinit static NuMC3DS_Hook local_hook{};
constinit static Cost local_cost{};
constinit static int in_local_tick{};
/* new entities per type (Level::addEntity, third argument -> owning pointer -> entity) */
enum : u32 { ADDED_SLOTS = 32 };
constinit static NuMC3DS_Hook add_hook{};
constinit static u32 added_vtables[ADDED_SLOTS]{}, added_counts[ADDED_SLOTS]{}, added_total{};
constinit static u32 last_report{};

static u32 to_us(u32 ticks) {
    return static_cast<u32>(static_cast<unsigned long long>(ticks) * 1000u / TICKS_PER_MS);
}

static void field(char *line, unsigned *length, const char *name, u32 value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, static_cast<int>(value));
}

static void hex_field(char *line, unsigned *length, u32 value) {
    char digits[9];
    for (int i = 7; i >= 0; i--) {
        digits[i] = "0123456789abcdef"[value & 15];
        value >>= 4;
    }
    digits[8] = 0;
    append(line, LINE_CAPACITY, length, digits);
}

static void report_added() {
    if (!added_total) {
        return;
    }
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS entity-added total=");
    append_int(line, sizeof(line), &length, static_cast<int>(added_total));
    for (u32 i = 0; i < ADDED_SLOTS; i++) {
        if (added_counts[i]) {
            append(line, sizeof(line), &length, " ");
            hex_field(line, &length, added_vtables[i]);
            append(line, sizeof(line), &length, ":");
            append_int(line, sizeof(line), &length, static_cast<int>(added_counts[i]));
        }
        added_vtables[i] = added_counts[i] = 0;
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    added_total = 0;
}

static void report(u32 at) {
    last_report = at;
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS client-cost");
    field(line, &length, " frames=", update_cost.calls);
    field(line, &length, " update-us=", to_us(update_cost.ticks));
    field(line, &length, " packets-us=", to_us(packets_cost.ticks));
    field(line, &length, " packets-calls=", packets_cost.calls);
    IncomingPacketBudgetStats budget = incoming_packet_budget_take_stats();
    field(line, &length, " packets-received=", budget.packets);
    field(line, &length, " packets-cutoffs=", budget.cutoffs);
    field(line, &length, " level-us=", to_us(level_cost.ticks));
    field(line, &length, " hud-us=", to_us(hud_cost.ticks));
    field(line, &length, " player-world-us=", to_us(world_cost.ticks));
    field(line, &length, " player-world-calls=", world_cost.calls);
    field(line, &length, " player-post-us=", to_us(post_cost.ticks));
    field(line, &length, " player-normal-us=", to_us(normal_cost.ticks));
    field(line, &length, " player-move-us=", to_us(move_cost.ticks));
    field(line, &length, " local-us=", to_us(local_cost.ticks));
    field(line, &length, " local-has-chunks-us=", to_us(chunks_cost.ticks));
    field(line, &length, " local-has-chunks-calls=", chunks_cost.calls);
    field(line, &length, " local-material-us=", to_us(material_cost.ticks));
    field(line, &length, " local-material-calls=", material_cost.calls);
    field(line, &length, " local-block-ids=", block_id_calls);
    field(line, &length, " local-aabbs-us=", to_us(aabbs_ticks));
    field(line, &length, " local-aabbs-calls=", aabbs_calls);
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    report_added();
    update_cost = packets_cost = level_cost = hud_cost = {};
    world_cost = post_cost = normal_cost = move_cost = {};
    chunks_cost = material_cost = {};
    block_id_calls = aabbs_ticks = aabbs_calls = 0;
    local_cost = {};
}

/* every wrapper passes r0-r3 and a 32-bit result through, only wrap functions with at most four word arguments
   and a 32-bit (or no) result: a 64-bit helper wrapped here corrupted every 64-bit division in the game */
using PassFn = u32 (*)(void *, void *, void *, void *);

static u32 timed(Cost *cost, const NuMC3DS_Hook *hook, void *a, void *b, void *c, void *d) {
    u32 started = network_clock_ticks();
    u32 result = reinterpret_cast<PassFn>(hook->trampoline)(a, b, c, d);
    cost->ticks += network_clock_ticks() - started;
    cost->calls++;
    return result;
}

static u32 on_update(void *a, void *b, void *c, void *d) {
    if (!sd_logger_enabled()) {
        return reinterpret_cast<PassFn>(update_hook.trampoline)(a, b, c, d);
    }
    u32 result = timed(&update_cost, &update_hook, a, b, c, d);
    u32 at = network_clock_ticks();
    if (at - last_report >= REPORT_INTERVAL_TICKS) {
        report(at);
    }
    return result;
}

static u32 on_packets(void *a, void *b, void *c, void *d) {
    return timed(&packets_cost, &packets_hook, a, b, c, d);
}

static u32 on_level_tick(void *a, void *b, void *c, void *d) {
    return timed(&level_cost, &level_hook, a, b, c, d);
}

static u32 on_hud_tick(void *a, void *b, void *c, void *d) {
    return timed(&hud_cost, &hud_hook, a, b, c, d);
}

static u32 on_player_world(void *a, void *b, void *c, void *d) {
    in_world_tick++;
    u32 result = timed(&world_cost, &world_hook, a, b, c, d);
    in_world_tick--;
    return result;
}

static u32 inside_world(Cost *cost, const NuMC3DS_Hook *hook, void *a, void *b, void *c, void *d) {
    return (in_world_tick || in_local_tick) ? timed(cost, hook, a, b, c, d)
                                            : reinterpret_cast<PassFn>(hook->trampoline)(a, b, c, d);
}

static u32 on_player_post(void *a, void *b, void *c, void *d) {
    return inside_world(&post_cost, &post_hook, a, b, c, d);
}

static u32 on_player_normal(void *a, void *b, void *c, void *d) {
    return inside_world(&normal_cost, &normal_hook, a, b, c, d);
}

static u32 on_has_chunks(void *a, void *b, void *c, void *d) {
    return inside_world(&chunks_cost, &chunks_hook, a, b, c, d);
}

static u32 on_player_move(void *a, void *b, void *c, void *d) {
    return inside_world(&move_cost, &move_hook, a, b, c, d);
}

static u32 on_local_tick(void *a, void *b, void *c, void *d) {
    in_local_tick++;
    aabbs_in_local = 1;
    u32 result = timed(&local_cost, &local_hook, a, b, c, d);
    in_local_tick--;
    aabbs_in_local = in_local_tick != 0;
    return result;
}

static u32 on_add_entity(void *a, void *b, void *c, void *d) {
    void *const *owner = static_cast<void *const *>(c);
    if (sd_logger_enabled() && owner && *owner) {
        u32 vtable = *static_cast<const u32 *>(*owner);
        u32 slot = (vtable >> 3) % ADDED_SLOTS;
        for (u32 probe = 0; probe < ADDED_SLOTS; probe++, slot = (slot + 1) % ADDED_SLOTS) {
            if (added_vtables[slot] == vtable || !added_counts[slot]) {
                added_vtables[slot] = vtable;
                added_counts[slot]++;
                break;
            }
        }
        added_total++;
    }
    return reinterpret_cast<PassFn>(add_hook.trampoline)(a, b, c, d);
}

static u32 on_material(void *a, void *b, void *c, void *d) {
    return inside_world(&material_cost, &material_hook, a, b, c, d);
}

static u32 on_block_id(void *a, void *b, void *c, void *d) {
    if (in_local_tick) {
        block_id_calls++;
    }
    return reinterpret_cast<PassFn>(block_id_hook.trampoline)(a, b, c, d);
}

extern "C" u32 aabbs_now() {
    return network_clock_ticks();
}

[[gnu::naked]] static void on_fetch_aabbs() {
    __asm__ volatile(
        "mov ip, sp\n"
        "lsr ip, ip, #20\n"
        "cmp ip, #0xff\n" /* main thread stack: 0x0FFxxxxx */
        "ldreq ip, =aabbs_in_local\n"
        "ldreq ip, [ip]\n"
        "cmpeq ip, #1\n"
        "ldr ip, =aabbs_trampoline\n"
        "ldr ip, [ip]\n"
        "bxne ip\n"
        "ldr ip, =aabbs_saved\n"
        "stmia ip, {r0-r3, lr}\n"
        "bl aabbs_now\n"
        "ldr ip, =aabbs_started\n"
        "str r0, [ip]\n"
        "ldr ip, =aabbs_saved\n"
        "ldmia ip, {r0-r3}\n"
        "ldr ip, =aabbs_trampoline\n"
        "ldr ip, [ip]\n"
        "blx ip\n"
        "ldr ip, =aabbs_saved\n"
        "stmia ip, {r0-r1}\n"
        "bl aabbs_now\n"
        "ldr ip, =aabbs_started\n"
        "ldr r1, [ip]\n"
        "sub r0, r0, r1\n"
        "ldr ip, =aabbs_ticks\n"
        "ldr r1, [ip]\n"
        "add r1, r1, r0\n"
        "str r1, [ip]\n"
        "ldr ip, =aabbs_calls\n"
        "ldr r1, [ip]\n"
        "add r1, r1, #1\n"
        "str r1, [ip]\n"
        "ldr ip, =aabbs_saved\n"
        "ldmia ip, {r0-r1}\n"
        "ldr lr, [ip, #16]\n"
        "bx lr\n"
        ".ltorg\n");
}

int client_update_cost_install() {
    int result = hook_install_layer_pair(&update_hook, SEAM_ClientInstance_update, on_update, 0xE92D4010u, 0xE1A04000u);
    if (!result) {
        result = hook_install_layer_pair(&packets_hook, SEAM_NetworkHandler_dispatchIncomingPackets, on_packets,
                                         0xE92D4FF0u, 0xE24DD05Cu);
    }
    if (!result) {
        result = hook_install_layer_pair(&level_hook, SEAM_Level_tick, on_level_tick, 0xE92D47F0u, 0xE24DD028u);
    }
    if (!result) {
        result = hook_install_layer_pair(&hud_hook, SEAM_HudScreen_tick, on_hud_tick, 0xE92D41F0u, 0xE1A04000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&world_hook, SEAM_Player_tickWorld, on_player_world, 0xE92D47F0u, 0xE1A05000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&post_hook, SEAM_player_post_tick, on_player_post, 0xE92D4070u, 0xE1A05001u);
    }
    if (!result) {
        result = hook_install_layer_pair(&normal_hook, 0x001931ECu /* LocalPlayer::normalTick */, on_player_normal, 0xE92D4FF0u, 0xE1A04000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&move_hook, SEAM_Entity_move, on_player_move, 0xE92D4FF0u, 0xE1A04000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&local_hook, 0x001998A8u, on_local_tick, 0xE92D4FF0u, 0xE2804A01u);
    }
    if (!result) {
        result = hook_install_layer_pair(&chunks_hook, SEAM_BlockSource_hasChunksAt, on_has_chunks, 0xE92D4070u, 0xE1A04000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&add_hook, SEAM_Level_addEntity, on_add_entity, 0xE92D4FF0u, 0xE24DD064u);
    }
    if (!result) {
        result = hook_install_layer_pair(&material_hook, 0x00177048u /* BlockSource::containsMaterial */, on_material,
                                         0xE92D4FF7u, 0xE24DD018u);
    }
    if (!result) {
        result = hook_install_layer_pair(&block_id_hook, SEAM_BlockSource_getBlockId, on_block_id, 0xE92D40F0u,
                                         0xE1A04000u);
    }
    if (!result) {
        result = hook_install_layer_pair(&aabbs_hook, 0x0017818Cu /* BlockSource::fetchAABBs */,
                                         reinterpret_cast<void *>(on_fetch_aabbs), 0xE92D4FFFu, 0xE280C04Cu);
        aabbs_trampoline = aabbs_hook.trampoline;
    }
    return result;
}
