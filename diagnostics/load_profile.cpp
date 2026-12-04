#include <atomic>
#include "ui_screen_vtables.h"
#include "game_views.h"
#include "load_profile.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/state.h"
#include "../core/seams.h"
#include "../core/util/string_util.h"

enum {
    FILE_MANAGER_ERROR_LATCHED = 0x220,
};

enum {
    MINECRAFT_SESSION = 0x5C,
};

using u64 = unsigned long long;

void load_profile_romfs_cache(const char *archive, unsigned bytes) {
    if (!sd_logger_enabled()) {
        return;
    }
    char line[96];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS romfs-cache archive=");
    append(line, sizeof(line), &length, archive);
    append(line, sizeof(line), &length, " bytes=");
    append_int(line, sizeof(line), &length, static_cast<int>(bytes));
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

/* ONCE: first calls logged as load-stage lines (boot stages)
   SUM: summed into a load-sum line at next report
   EACH: every call logged as load-stage
   SLOW: calls over SLOW_MS logged w/ object vtable
   SLOW_PATH: SUM, plus calls over SLOW_MS logged w/ the native path string from the 3rd arg */
enum { ONCE, SUM, EACH, SLOW, SLOW_PATH };

struct Stage {
    const char *name;
    u32 target, expected0, expected1;
    unsigned char kind;
};

/* addresses and prologues read from USA 1.9.19 code.bin, the loader thread
   body is InitializeGameWorker (entered at 0x0022DA88, before its first push) */
static const Stage stages[] = {
    {"splash-main", 0x0022D344u, 0xE92D4FF0u, 0xE3A05000u, ONCE},
    {"loader-thread", 0x0022DA88u, 0xE1A00000u, 0xE92D4FF0u, ONCE},
    {"sound-fmod", 0x001AE244u, 0xE92D4FFFu, 0xE24DD04Cu, ONCE},
    {"materials", 0x00226D6Cu, 0xE92D4070u, 0xE24DD038u, ONCE},
    {"renderer-init", 0x00226E78u, 0xE92D41F0u, 0xE24DD080u, ONCE},
    {"client-instance", 0x00252494u, 0xE92D4FFFu, 0xE1A04000u, ONCE},
    {"packs-init", 0x0022BDD4u, 0xE92D40F0u, 0xE1A06001u, ONCE},
    {"builtin-packs", 0x00451C88u, 0xE92D41F0u, 0xE24DD028u, ONCE},
    {"pack-textures", 0x0022CEB0u, 0xE92D4FF0u, 0xE1A04000u, ONCE},
    {"texture-list", 0x004F450Cu, 0xE92D4FF3u, 0xE24DDF43u, ONCE},
    {"fonts", 0x0055ED60u, 0xE92D43F0u, 0xE24DD044u, ONCE},
    {"languages", 0x0055F6FCu, 0xE92D4FF0u, 0xE24DD06Cu, ONCE},
    {"entity-renderers", 0x00444E14u, 0xE92D47F0u, 0xE1A05000u, ONCE},
    {"gui-sprites", 0x0028B50Cu, 0xE92D4070u, 0xE24DD048u, ONCE},
    {"hud", 0x0062E730u, 0xE92D40F0u, 0xE24DD044u, ONCE},
    {"game-worker", 0x002D50E0u, 0xE92D47F0u, 0xE24DD040u, ONCE},
    {"text-config", 0x00395F78u, 0xE92D4FF1u, 0xE24DDF5Au, ONCE},
    {"auth", 0x003ABE38u, 0xE92D40F0u, 0xE24DD014u, ONCE},
    {"eventing", 0x00368DC4u, 0xE92D43F0u, 0xE24DD06Cu, ONCE},
    {"terrain-atlas", 0x0022874Cu, 0xE92D4FF0u, 0xE24DD03Cu, ONCE},
    {"atlas-metadata", 0x001F15B0u, 0xE92D4FF0u, 0xE24DDF7Du, ONCE},
    {"entity-definitions", 0x004175C8u, 0xE92D43F0u, 0xE3A05000u, ONCE},
    {"definitions-load", 0x00410F34u, 0xE92D4FF3u, 0xE24DDFE9u, ONCE},
    {"pack-group-files", 0x00701338u, 0xE92D40F0u, 0xE1B05002u, SUM},
    {"json-parse", 0x0057E370u, 0xE92D40F8u, 0xE1A04000u, SUM},
    {"component-groups", 0x00311B14u, 0xE92D4FFFu, 0xE1A04002u, SUM},
    {"legacy-upgrade", 0x00412610u, 0xE92D47F0u, 0xE1A05001u, SUM},
    {"entity-events", 0x0040E24Cu, 0xE92D47F0u, 0xE24DD0D0u, SUM},
    /* file system: asset-read is File::readFileToString, stream-init the
       nn::fs open beneath every FileManager stream, dir-read one entry */
    {"asset-read", 0x002BBF14u, 0xE92D41F0u, 0xE24DD028u, SLOW_PATH},
    {"stream-init", 0x0012D014u, 0xE92D41F0u, 0xE1A05000u, SUM},
    {"stream-read", 0x0018AE18u, 0xE92D41F0u, 0xE1A06000u, SUM},
    {"fs-read", 0x0011B060u, 0xE92D43F0u, 0xE24DD00Cu, SUM},
    {"dir-read", 0x004AC890u, 0xE3500000u, 0x13510000u, SUM},
    /* worlds: list, edit, load and save */
    {"level-dat-read", 0x004738A8u, 0xE92D4FF0u, 0xE24DDF57u, SUM},
    {"edit-world-setup", 0x002C7ECCu, 0xE92D4FF0u, 0xE1A04000u, EACH},
    {"create-world-setup", 0x003F74F4u, 0xE92D4FF0u, 0xE24DD014u, EACH},
    {"screen-init", 0x00620D24u, 0xE92D4070u, 0xE1A04000u, SLOW},
    {"chunk-load", 0x001BEDC4u, 0xE92D47F0u, 0xE2804014u, SUM},
    {"chunk-save", 0x001BEF58u, 0xE92D4FF0u, 0xE2805014u, SUM},
    {"level-dat-save", 0x0047353Cu, 0xE92D4070u, 0xE1A05001u, EACH},
    {"level-dat-write", 0x00473708u, 0xE92D43F0u, 0xE24DDF4Bu, EACH},
    {"spawn-mob", 0x006450A0u, 0xE92D47F0u, 0xE24DD010u, SUM},
    /* fixed slot database open: StorageIndex_syncChunkStorage loads the index
       (or recovers it), removes stale slot files and flushes the slots */
    {"slotdb-sync", 0x007D17E4u, 0xE92D4070u, 0xE1A05000u, EACH},
    {"slotdb-load-index", 0x007D3A08u, 0xE92D40F0u, 0xE24DD01Cu, EACH},
    {"slotdb-recover", 0x007D184Cu, 0xE92D41F0u, 0xE1A04000u, EACH},
    {"slotdb-remove-stale", 0x007D42A4u, 0xE92D43F0u, 0xE24DD03Cu, EACH},
    {"slotdb-flush", 0x007D1BE4u, 0xE92D4FF0u, 0xE24DD0BCu, EACH},
    {"slotdb-reconcile", 0x007D4068u, 0xE92D4FF0u, 0xE24DD014u, EACH},
    {"slotdb-enumerate", 0x007D45B4u, 0xE92D41F0u, 0xE24DD018u, EACH},
    {"slotdb-validate", 0x007D3FB4u, 0xE92D4038u, 0xE1A04000u, SUM},
    {"entity-construct", SEAM_EntityFactory_createEntityByDefinition, 0xE92D47F0u, 0xE1A04000u, SUM},
    {"entity-groups-apply", SEAM_Entity_applyDefinitionGroupStack, 0xE2801B03u, 0xE92D4038u, SUM},
    {"entity-spawn-action", SEAM_Mob_invokeSpawnAction, 0xE59011A8u, 0xE3510000u, SUM},
    {"entity-insert", SEAM_Level_addEntity, 0xE92D4FF0u, 0xE24DD064u, SUM},
    {"entity-factory", SEAM_EntityFactory_Create, 0xE92D4FF8u, 0xE3A05000u, SUM},
};

enum {
    STAGES = sizeof(stages) / sizeof(stages[0]),
    LOGGED_CALLS = 3,
    LINE_CAPACITY = 200,
    SLOW_MS = 10,
    FRAME_GAP_MS = 100,
};

constinit static NuMC3DS_Hook hooks[STAGES]{}, frame_hook{};
constinit static std::atomic<u32> calls[STAGES]{};
constinit static std::atomic<u32> sum_ms[STAGES]{};
constinit static u32 max_ms[STAGES]{};
constinit static u32 last_frame{};

unsigned load_profile_now_ms() {
    return (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
}

static void field(char *line, unsigned *length, const char *name, u32 value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, static_cast<int>(value));
}

static void stage_line(const char *name, u32 started, u32 elapsed, u32 call, u32 vtable, const char *path) {
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS load-stage name=");
    append(line, sizeof(line), &length, name);
    field(line, &length, " at=", started);
    field(line, &length, " ms=", elapsed);
    field(line, &length, " call=", call);
    if (vtable) {
        field(line, &length, " vtable=", vtable);
    }
    if (path) {
        append(line, sizeof(line), &length, " path=");
        append(line, sizeof(line), &length, path);
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

void load_profile_mark(const char *name, unsigned started_ms) {
    if (sd_logger_enabled()) {
        stage_line(name, started_ms, load_profile_now_ms() - started_ms, 1, 0, nullptr);
    }
}

static void finish(u32 index, u32 started, u32 object, u32 path_argument) {
    u32 elapsed = load_profile_now_ms() - started;
    u32 call = std::atomic_fetch_add_explicit(&calls[index], 1, std::memory_order_relaxed) + 1;
    switch (stages[index].kind) {
        case SLOW_PATH:
            if (elapsed >= SLOW_MS && path_argument) {
                stage_line(stages[index].name, started, elapsed, call, 0,
                           *reinterpret_cast<const char *const *>(path_argument));
            }
            /* fall through */
        case SUM:
            std::atomic_fetch_add_explicit(&sum_ms[index], elapsed, std::memory_order_relaxed);
            if (elapsed > max_ms[index]) {
                max_ms[index] = elapsed;
            }
            return;
        case SLOW:
            if (elapsed >= SLOW_MS) {
                stage_line(stages[index].name, started, elapsed, call,
                           object ? *reinterpret_cast<const u32 *>(object) : 0, nullptr);
            }
            return;
        case ONCE:
            if (call > LOGGED_CALLS) {
                break;
            }
            /* fall through */
        default:
            stage_line(stages[index].name, started, elapsed, call, 0, nullptr);
            break;
    }
    /* Sums gathered inside a stage are reported when it ends */
    load_profile_report();
}

using Forward = u64 (*)(u32, u32, u32, u32, u32, u32, u32, u32);

/* Forward up to eight integer argument words, reading words after the fourth from the caller's stack */
#define STAGE_WRAPPER(i)                                                                     \
    static u64 stage_##i(u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h) {           \
        if (!sd_logger_enabled()) {                                                          \
            return (reinterpret_cast<Forward>(hooks[i].trampoline))(a, b, c, d, e, f, g, h); \
        }                                                                                    \
        u32 started = load_profile_now_ms();                                                 \
        u64 result = reinterpret_cast<Forward>(hooks[i].trampoline)(a, b, c, d, e, f, g, h); \
        finish(i, started, a, c);                                                            \
        return result;                                                                       \
    }
STAGE_WRAPPER(0)
STAGE_WRAPPER(1)
STAGE_WRAPPER(2)
STAGE_WRAPPER(3)
STAGE_WRAPPER(4)
STAGE_WRAPPER(5)
STAGE_WRAPPER(6)
STAGE_WRAPPER(7)
STAGE_WRAPPER(8)
STAGE_WRAPPER(9)
STAGE_WRAPPER(10)
STAGE_WRAPPER(11)
STAGE_WRAPPER(12)
STAGE_WRAPPER(13)
STAGE_WRAPPER(14)
STAGE_WRAPPER(15)
STAGE_WRAPPER(16)
STAGE_WRAPPER(17)
STAGE_WRAPPER(18)
STAGE_WRAPPER(19)
STAGE_WRAPPER(20)
STAGE_WRAPPER(21)
STAGE_WRAPPER(22)
STAGE_WRAPPER(23)
STAGE_WRAPPER(24)
STAGE_WRAPPER(25)
STAGE_WRAPPER(26)
STAGE_WRAPPER(27)
STAGE_WRAPPER(28)
STAGE_WRAPPER(29)
STAGE_WRAPPER(30)
STAGE_WRAPPER(31)
STAGE_WRAPPER(32)
STAGE_WRAPPER(33)
STAGE_WRAPPER(34)
STAGE_WRAPPER(35)
STAGE_WRAPPER(36)
STAGE_WRAPPER(37)
STAGE_WRAPPER(38)
STAGE_WRAPPER(39)
STAGE_WRAPPER(40)
STAGE_WRAPPER(41)
STAGE_WRAPPER(42)
STAGE_WRAPPER(43)
STAGE_WRAPPER(44)
STAGE_WRAPPER(45)
STAGE_WRAPPER(46)
STAGE_WRAPPER(47)
STAGE_WRAPPER(48)
STAGE_WRAPPER(49)
STAGE_WRAPPER(50)
STAGE_WRAPPER(51)
STAGE_WRAPPER(52)
STAGE_WRAPPER(53)
STAGE_WRAPPER(54)

static u64 (*const wrappers[])(u32, u32, u32, u32, u32, u32, u32, u32) = {
    stage_0,  stage_1,  stage_2,  stage_3,  stage_4,  stage_5,  stage_6,  stage_7,  stage_8,  stage_9,
    stage_10, stage_11, stage_12, stage_13, stage_14, stage_15, stage_16, stage_17, stage_18, stage_19,
    stage_20, stage_21, stage_22, stage_23, stage_24, stage_25, stage_26, stage_27, stage_28, stage_29,
    stage_30, stage_31, stage_32, stage_33, stage_34, stage_35, stage_36, stage_37, stage_38, stage_39,
    stage_40, stage_41, stage_42, stage_43, stage_44, stage_45, stage_46, stage_47, stage_48, stage_49,
    stage_50, stage_51, stage_52, stage_53, stage_54,
};

static_assert(sizeof(wrappers) / sizeof(wrappers[0]) == STAGES, "Every load stage has a wrapper");

void load_profile_report() {
    if (!sd_logger_enabled()) {
        return;
    }
    for (u32 i = 0; i < STAGES; i++) {
        if (stages[i].kind != SUM && stages[i].kind != SLOW_PATH) {
            continue;
        }
        u32 count = std::atomic_exchange_explicit(&calls[i], 0, std::memory_order_relaxed);
        u32 total = std::atomic_exchange_explicit(&sum_ms[i], 0, std::memory_order_relaxed);
        u32 longest = max_ms[i];
        max_ms[i] = 0;
        if (!count) {
            continue;
        }
        char line[LINE_CAPACITY];
        unsigned length = 0;
        append(line, sizeof(line), &length, "NuMC3DS load-sum name=");
        append(line, sizeof(line), &length, stages[i].name);
        field(line, &length, " calls=", count);
        field(line, &length, " ms=", total);
        field(line, &length, " max-ms=", longest);
        append(line, sizeof(line), &length, "\n");
        s->host.debug_string(line, length);
    }
}

/* ClientInstance::update runs once per main-thread frame, including menus, report long frame gaps with the
   stage totals accumulated during them */
static void frame(void *client, int paused) {
    if (sd_logger_enabled()) {
        u32 now = load_profile_now_ms();
        u32 gap = now - last_frame;
        if (last_frame && gap >= FRAME_GAP_MS) {
            char line[LINE_CAPACITY];
            unsigned length = 0;
            append(line, sizeof(line), &length, "NuMC3DS frame-gap");
            field(line, &length, " at=", now);
            field(line, &length, " ms=", gap);
            append(line, sizeof(line), &length, "\n");
            s->host.debug_string(line, length);
            load_profile_report();
        }
        last_frame = now;
    }
    reinterpret_cast<void (*)(void *, int)>(frame_hook.trampoline)(client, paused);
}

/* FileManager::_recordStreamError(manager, result, context) latches selected FS failures and ends the world
   with worldError.writeCorrupted, log each observed failure with its context, caller, and latch result */
constinit static NuMC3DS_Hook stream_error_hook{};
constinit static NuMC3DS_Hook stream_open_hook{};

static void append_hex(char *line, unsigned capacity, unsigned *length, u32 value) {
    char digits[11] = "0x";
    for (u32 i = 0; i < 8; i++) {
        digits[2 + i] = "0123456789ABCDEF"[(value >> (28 - 4 * i)) & 15];
    }
    digits[10] = 0;
    append(line, capacity, length, digits);
}

static u32 open_stream(void *manager, int mount, void *stream, const char *path, u32 mode) {
    const u32 result = reinterpret_cast<u32 (*)(void *, int, void *, const char *, u32)>(
        stream_open_hook.trampoline)(manager, mount, stream, path, mode);
    if (static_cast<s32>(result) < 0 && sd_logger_enabled()) {
        char line[LINE_CAPACITY];
        unsigned length = 0;
        append(line, sizeof(line), &length, "NuMC3DS fs-open-failed result=");
        append_hex(line, sizeof(line), &length, result);
        field(line, &length, " mount=", mount);
        field(line, &length, " mode=", mode);
        append(line, sizeof(line), &length, " path=");
        append(line, sizeof(line), &length, path ? path : "");
        append(line, sizeof(line), &length, "\n");
        s->host.debug_string(line, length);
    }
    return result;
}

static void stream_error(u8 *manager, u32 result, const char *context) {
    reinterpret_cast<void (*)(u8 *, u32, const char *)>(stream_error_hook.trampoline)(manager, result, context);
    if (static_cast<s32>(result) >= 0 || !sd_logger_enabled()) {
        return;
    }
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS fs-error result=");
    append_hex(line, sizeof(line), &length, result);
    field(line, &length, " latched=", manager[FILE_MANAGER_ERROR_LATCHED]);
    append(line, sizeof(line), &length, " caller=");
    append_hex(line, sizeof(line), &length, reinterpret_cast<u32>(__builtin_return_address(0)));
    append(line, sizeof(line), &length, " context=");
    append(line, sizeof(line), &length, context ? context : "");
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

/* ClientInstance vtable slot 2 (0x002511A0) builds the "worldError.writeCorrupted" disconnect screen and leaves
   the world. callers logged as return addrs found on the stack: code words right after a BL/BLX */
constinit static NuMC3DS_Hook world_error_hook{};

static int is_return_address(u32 value) {
    if (value < 0x00100004u || value >= 0x00918000u || (value & 3)) {
        return 0;
    }
    u32 previous = *reinterpret_cast<const u32 *>(value - 4);
    return (previous & 0x0F000000u) == 0x0B000000u || (previous & 0xFE000000u) == 0xFA000000u ||
           (previous & 0x0FFFFFF0u) == 0x012FFF30u;
}

static void world_error(void *client) {
    if (sd_logger_enabled()) {
        char line[LINE_CAPACITY];
        unsigned length = 0;
        append(line, sizeof(line), &length, "NuMC3DS world-error caller=");
        append_hex(line, sizeof(line), &length, reinterpret_cast<u32>(__builtin_return_address(0)));
        append(line, sizeof(line), &length, " stack=");
        const u32 *stack = static_cast<const u32 *>(__builtin_frame_address(0));
        for (u32 i = 0, found = 0; i < 512 && found < 10; i++) {
            if (is_return_address(stack[i])) {
                append_hex(line, sizeof(line), &length, stack[i]);
                append(line, sizeof(line), &length, " ");
                found++;
            }
        }
        append(line, sizeof(line), &length, "\n");
        s->host.debug_string(line, length);
        /* Minecraft::update sets the flag when levelStorage->vtable[0x24]
           (isCorrupted) is true: Minecraft at client+0x1C, its session at
           +0x5C, the session's Level at +4 */
        auto *minecraft = static_cast<u8 *>(static_cast<ClientInstanceView *>(client)->storage_owner);
        u8 *session = minecraft ? *reinterpret_cast<u8 **>(minecraft + MINECRAFT_SESSION) : nullptr;
        void *level = session ? *reinterpret_cast<void **>(session + 4) : nullptr;
        u32 *storage = level ? reinterpret_cast<u32 *(*)(void *)>(0x005C85D8u)(level) : nullptr;
        length = 0;
        append(line, sizeof(line), &length, "NuMC3DS world-error storage=");
        append_hex(line, sizeof(line), &length, reinterpret_cast<u32>(storage));
        if (storage) {
            const u32 *vtable = reinterpret_cast<const u32 *>(storage[0]);
            append(line, sizeof(line), &length, " vtable=");
            append_hex(line, sizeof(line), &length, reinterpret_cast<u32>(vtable));
            append(line, sizeof(line), &length, " corrupted-fn=");
            append_hex(line, sizeof(line), &length, vtable[SCREEN_VTBL_CLOSED]);
            append(line, sizeof(line), &length, " words=");
            for (u32 i = 1; i < 8; i++) {
                append_hex(line, sizeof(line), &length, storage[i]);
                append(line, sizeof(line), &length, " ");
            }
        }
        append(line, sizeof(line), &length, "\n");
        s->host.debug_string(line, length);
    }
    reinterpret_cast<void (*)(void *)>(world_error_hook.trampoline)(client);
}

/* unavailable hooks leave their profiling stages disabled */
int load_profile_install() {
    for (u32 i = 0; i < STAGES; i++) {
        (void)hook_install_layer_pair(&hooks[i], stages[i].target, wrappers[i], stages[i].expected0,
                                      stages[i].expected1);
    }
    (void)hook_install_layer_pair(&frame_hook, SEAM_ClientInstance_update, frame, 0xE92D4010u, 0xE1A04000u);
    (void)hook_install_layer_pair(&stream_error_hook, 0x00132568u, stream_error, 0xE92D4070u, 0xE1A04000u);
    (void)hook_install_layer_pair(&stream_open_hook, SEAM_FileManager_tryInitializeFileStream, open_stream,
                                  0xE92D41F0u, 0xE1A05000u);
    (void)hook_install_layer_pair(&world_error_hook, 0x002511A0u, world_error, 0xE92D4FF0u, 0xE1A06000u);
    return 0;
}
