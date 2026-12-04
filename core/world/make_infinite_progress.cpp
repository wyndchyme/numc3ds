#include "make_infinite_progress.h"
#include "storage/world_backup.h"
#include "storage/world_expansion.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../world_transfer/world_transfer_service.h"
#include "../ui/framework/ui_localize.h"
#include "../ui/framework/ui_seam_bridge.h"
#include "../state.h"
#include "game_views.h"

enum ConversionPhase { MAKE_INFINITE_BACKUP, MAKE_INFINITE_SAVE, MAKE_INFINITE_DONE, MAKE_INFINITE_FAILED };

struct MakeInfiniteProgress {
    const void *const *vtable;
    u8 flags;
    u8 reserved[3];
    void *game;
    void *chooser;
    WorldBackup *backup;
    ConversionPhase phase;
    int started;
    char id[129];
    char path[WT_FS_MAX_PATH];
    char suffix[96];
};

constinit static MakeInfiniteProgress *active{};

static void start(MakeInfiniteProgress *handler) {
    if (handler->started) {
        return;
    }
    handler->started = 1;
    void *worker = reinterpret_cast<void *(*)(int)>(SEAM_FrameworkCallbackTable_getEntry)(1);
    if (!worker || !world_expansion_can_expand_saved_world(handler->path)) {
        handler->phase = MAKE_INFINITE_FAILED;
        return;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_BackGroundWorker_sync)(worker);
    handler->backup = world_backup_begin(handler->id);
    if (!handler->backup) {
        handler->phase = MAKE_INFINITE_FAILED;
    }
}

static void tick(MakeInfiniteProgress *handler) {
    start(handler);
    if (handler->phase != MAKE_INFINITE_BACKUP) {
        return;
    }
    int result = world_backup_poll(handler->backup);
    if (!result) {
        return;
    }
    handler->phase = MAKE_INFINITE_SAVE;
    if (result > 0) {
        world_transfer_summary_invalidate();
    }
    if (result > 0 && world_expansion_commit(handler->path, world_backup_path(handler->backup), handler->suffix)) {
        handler->phase = MAKE_INFINITE_DONE;
        reinterpret_cast<void (*)(void *, int)>(SEAM_ScreenChooser_schedulePopScreen)(handler->chooser, 2);
    } else {
        handler->phase = MAKE_INFINITE_FAILED;
    }
    world_backup_close(handler->backup);
    handler->backup = nullptr;
}

static void destroy(MakeInfiniteProgress *handler) {
    world_backup_close(handler->backup);
    handler->backup = nullptr;
}

static void delete_handler(MakeInfiniteProgress *handler) {
    destroy(handler);
    if (active == handler) {
        active = nullptr;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_GameHeap_freeIfNonNull)(handler);
}

static void noop(void *) {
}

static int status(const MakeInfiniteProgress *handler) {
    /* completion returns to world selection, status 0x10 would enter gameplay */
    return handler->phase == MAKE_INFINITE_FAILED ? 0x40000004 : 4;
}

static void message(u32 *out, const MakeInfiniteProgress *handler) {
    const char *key = "menu.makingBackup";
    const char *fallback = "Making backup...";
    if (handler->phase == MAKE_INFINITE_SAVE || handler->phase == MAKE_INFINITE_DONE) {
        key = "menu.saving";
        fallback = "Saving world";
    } else if (handler->phase == MAKE_INFINITE_FAILED) {
        key = "numc3ds.worldConversion.failed";
        fallback = "Could not convert the world.";
    }
    ui_localized_string(key, fallback, out);
}

static const void *const handler_vtable[] = {
    reinterpret_cast<void *>(destroy), reinterpret_cast<void *>(delete_handler), reinterpret_cast<void *>(start),
    reinterpret_cast<void *>(tick),    reinterpret_cast<void *>(noop),           reinterpret_cast<void *>(noop),
    reinterpret_cast<void *>(status),  reinterpret_cast<void *>(noop),           reinterpret_cast<void *>(message),
    reinterpret_cast<void *>(noop),    reinterpret_cast<void *>(noop),           reinterpret_cast<void *>(noop)};

int make_infinite_progress_matches(const void *handler) {
    return handler && *static_cast<const void *const *>(handler) == handler_vtable;
}

float make_infinite_progress_percent(const void *handler) {
    return make_infinite_progress_matches(handler) &&
                   static_cast<const MakeInfiniteProgress *>(handler)->phase == MAKE_INFINITE_DONE
               ? 100.0f
               : 0.0f;
}

int make_infinite_progress_open(void *game, const char *world_id) {
    if (active || !game || !world_id || !*world_id || text_len(world_id) > 128 || !wt_fs_validate_relative(world_id) ||
        world_transfer_is_active()) {
        return 0;
    }
    MakeInfiniteProgress *handler = static_cast<MakeInfiniteProgress *>(reinterpret_cast<GameAllocWithSelector>(
        SEAM_Heap_allocWithSelector)(sizeof(*handler), reinterpret_cast<void *>(SEAM_game_alloc_selector)));
    if (!handler) {
        return 0;
    }
    zero(handler, sizeof(*handler));
    active = handler;
    handler->vtable = handler_vtable;
    handler->flags = 4;
    handler->game = game;
    handler->chooser = static_cast<MinecraftGameView *>(game)->screen_chooser;
    copy_text_checked(handler->id, sizeof(handler->id), world_id);
    if (!handler->chooser ||
        !wt_fs_join(handler->path, sizeof(handler->path), "extdata:/minecraftWorlds", handler->id)) {
        delete_handler(handler);
        return 0;
    }
    char old[80];
    ui_localized_label(old, sizeof(old), "generator.old", "Old");
    copy_text_checked(handler->suffix, sizeof(handler->suffix), "_");
    append_text_checked(handler->suffix, sizeof(handler->suffix), old);
    u32 title = 0, text = 0;
    ui_seam_string_init(&title, "menu.convertingLevel");
    ui_seam_string_init(&text, "menu.makingBackup");
    void *owned = handler;
    reinterpret_cast<void (*)(void *, const u32 *, const u32 *, void **)>(SEAM_ScreenChooser_pushProgressScreen)(
        handler->chooser, &title, &text, &owned);
    ui_seam_string_destroy(&text);
    ui_seam_string_destroy(&title);
    if (owned) {
        delete_handler(static_cast<MakeInfiniteProgress *>(owned));
        return 0;
    }
    return active == handler;
}
