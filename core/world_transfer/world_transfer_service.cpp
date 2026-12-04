#include "../../diagnostics/messages.h"
#include "../../diagnostics/world_transfer_trace.h"
#include "../../diagnostics/progress_trace.h"
#include "world_transfer_service.h"
#include "world_transfer_walk.h"
#include "world_transfer_ui.h"
#include "world_summary.h"
#include "world_summary_hooks.h"
#include "../world/world_meta.h"
#include "../world/world_thumbnail.h"
#include "../resourcepack/world_pack_service.h"
#include "../resourcepack/world_pack_bundle.h"
#include "../ui/framework/ui_localize.h"
#include "../ui/components/ui_widgets.h"
#include "../../diagnostics/load_profile.h"

enum {
    WT_MAX_CANDIDATES = 64,
    WT_STEPS_PER_TICK = 11,
    WT_PHASE_IDLE = 0,
    WT_PHASE_IMPORT_PREPARE = 9,
    WT_PHASE_IMPORT_COPY = 10,
    WT_PHASE_IMPORT_VERIFY_SOURCE = 11,
    WT_PHASE_IMPORT_VERIFY_TARGET = 12,
    WT_PHASE_IMPORT_PARSE = 13,
    WT_PHASE_IMPORT_COMMIT = 14,
    WT_PHASE_IMPORT_FINAL_VERIFY = 15,
    WT_PHASE_IMPORT_CLEANUP = 16,
    WT_PHASE_IMPORT_CLEANUP_RETRY = 17,
    WT_PHASE_EXPORT_PREPARE = 19,
    WT_PHASE_EXPORT_COPY = 20,
    WT_PHASE_EXPORT_VERIFY_SOURCE = 21,
    WT_PHASE_EXPORT_VERIFY_TARGET = 22,
    WT_PHASE_EXPORT_COMMIT = 23,
    WT_PHASE_EXPORT_FINAL_VERIFY = 24,
    WT_PHASE_EXPORT_PACK_MEASURE = 25,
    WT_PHASE_EXPORT_PACK_COPY = 26,
    WT_PHASE_EXPORT_PACK_MANIFEST = 27,
    WT_PHASE_DONE = 30,
    WT_PHASE_FAILED = 31,
    WT_TARGET_NAME_MAX = 16,
    WT_TARGET_SUFFIX_MAX = 3
};

struct WtCandidate {
    char name[WT_FS_MAX_PATH];
};

struct WtTransferState {
    int active;
    int operation;
    int phase;
    int closing;
    int cancel_requested;
    int pending_reopen;
    int completion_hold;
    int replace;
    int replace_armed;
    void *chooser;
    void *route_argument;
    int tab_index;
    WtTransferUi ui;
    void *progress_screen;
    void *cancel_button;
    u32 candidate_count;
    u32 candidate_index;
    u32 imported_count;
    int cleanup_pending;
    WtCandidate candidates[WT_MAX_CANDIDATES];
    char internal_source[WT_FS_MAX_PATH];
    char public_source[WT_FS_MAX_PATH];
    char stage[WT_FS_MAX_PATH];
    char final_path[WT_FS_MAX_PATH];
    char backup[WT_FS_MAX_PATH];
    char message[96];
    WtTransferJournalRecord journal;
    WtTransferJournalRecord cleanup_record;
    WtTransferManifest prepared_manifest;
    WtTransferManifest copied_manifest;
    WtWalk walk;
    WorldPackBundle *packs;
    NuMC3DS_Hook route_hook;
    u32 next_transaction;
};

/* transfer state and I/O buffers persist across the per-frame transfer steps */
constinit static WtTransferState wt_storage{};
constinit static WtTransferState *wt_runtime{};
#define wt (*wt_runtime)

[[gnu::noinline]] static void wt_set_phase(int phase, const char *name) {
    wt.phase = phase;
    progress_trace("transfer", name, "", wt.next_transaction, 0, 0);
    progress_trace_flush();
}

static void *wt_export_button() {
    return wt_runtime ? wt_ui_export_button(&wt.ui) : nullptr;
}

static const char wt_importing[] = "Importing worlds";
static const char wt_copying[] = "Copying world";
static const char wt_verifying[] = "Verifying world";
static const char wt_exporting[] = "Exporting world";
static const char wt_replacing[] = "Replacing export";
static const char wt_invalid[] = "Invalid world skipped";
static const char wt_capacity[] = "Not enough storage space";
static const char wt_cancelled[] = "Transfer cancelled";
static const char wt_cleanup[] = "Cleanup needed on SD card";
static const char wt_complete[] = "Transfer complete";

static void wt_set_message(const char *message) {
    progress_trace("transfer", "message", message, 0, 0, 0);
    const char *key = nullptr;
    char localized[96];
    if (message == wt_importing) {
        key = "numc3ds.transfer.import";
    } else if (message == wt_copying) {
        key = "numc3ds.transfer.copying";
    } else if (message == wt_verifying) {
        key = "numc3ds.transfer.verifying";
    } else if (message == wt_exporting) {
        key = "numc3ds.transfer.export";
    } else if (message == wt_replacing) {
        key = "numc3ds.transfer.replacing";
    } else if (message == wt_invalid) {
        key = "numc3ds.transfer.invalid";
    } else if (message == wt_capacity) {
        key = "numc3ds.transfer.capacity";
    } else if (message == wt_cancelled) {
        key = "numc3ds.transfer.cancelled";
    } else if (message == wt_cleanup) {
        key = "numc3ds.transfer.cleanup";
    } else if (message == wt_complete) {
        key = "numc3ds.transfer.complete";
    }
    if (key) {
        ui_localized_label(localized, sizeof(localized), key, message);
        copy_text_checked(wt.message, sizeof(wt.message), localized);
    } else {
        copy_text_checked(wt.message, sizeof(wt.message), message);
    }
}

static int wt_compare_names(const char *a, const char *b) {
    unsigned i = 0;
    while (a[i] && b[i] && a[i] == b[i]) {
        i++;
    }
    if (static_cast<unsigned char>(a[i]) < static_cast<unsigned char>(b[i])) {
        return -1;
    } else {
        if (static_cast<unsigned char>(a[i]) > static_cast<unsigned char>(b[i])) {
            return 1;
        } else {
            return 0;
        }
    }
}
static void wt_sort_candidates() {
    WtCandidate saved;
    for (u32 i = 1; i < wt.candidate_count; i++) {
        cp(&saved, &wt.candidates[i], sizeof(saved));
        u32 j = i;
        while (j && wt_compare_names(wt.candidates[j - 1].name, saved.name) > 0) {
            cp(&wt.candidates[j], &wt.candidates[j - 1], sizeof(saved));
            j--;
        }
        cp(&wt.candidates[j], &saved, sizeof(saved));
    }
}
static void wt_manifest_copy(WtTransferManifest *out, const WtTransferManifest *in) {
    if (out && in) {
        cp(out, in, sizeof(*out));
    }
}

static int wt_direct_candidate_valid(const char *path) {
    WtFsDirectory directory;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int count;
    char name[WT_FS_MAX_PATH];
    if (!wt_fs_open_directory(path, &directory)) {
        return 0;
    }
    for (;;) {
        if (!wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &count)) {
            wt_fs_close_directory(&directory);
            return 0;
        }
        if (count == 0) {
            break;
        }
        for (int i = 0; i < count; i++) {
            if (!wt_fs_entry_name_utf8(&entries[i], name, sizeof(name))) {
                wt_fs_close_directory(&directory);
                return 0;
            }
            if (streq(name, "import_lock")) {
                wt_fs_close_directory(&directory);
                return 0;
            }
            if (streq(name, "level.dat")) {
                char is_dir = wt_fs_entry_is_directory(&entries[i]);
                if (!is_dir && wt_fs_entry_size(&entries[i]) > 0) {
                    wt_fs_close_directory(&directory);
                    return 1;
                }
            }
        }
    }
    wt_fs_close_directory(&directory);
    return 0;
}

static int wt_scan_candidates() {
    WtFsDirectory directory;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int count;
    char name[WT_FS_MAX_PATH], path[WT_FS_MAX_PATH];
    wt.candidate_count = 0;
    if (!wt_fs_open_directory("sdmc:/Minecraft 3DS/ImportedWorlds", &directory)) {
        return 0;
    }
    for (;;) {
        if (!wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &count)) {
            wt_fs_close_directory(&directory);
            return -1;
        }
        if (count == 0) {
            break;
        }
        for (int i = 0; i < count && wt.candidate_count < WT_MAX_CANDIDATES; i++) {
            if (!wt_fs_entry_is_directory(&entries[i]) || !wt_fs_entry_name_utf8(&entries[i], name, sizeof(name)) ||
                !wt_fs_validate_relative(name) || streq(name, "import_lock")) {
                continue;
            }
            if (!wt_fs_join(path, sizeof(path), "sdmc:/Minecraft 3DS/ImportedWorlds", name)) {
                continue;
            }
            if (wt_direct_candidate_valid(path)) {
                copy_text_checked(wt.candidates[wt.candidate_count].name,
                                  sizeof(wt.candidates[wt.candidate_count].name), name);
                wt.candidate_count++;
            }
        }
    }
    wt_fs_close_directory(&directory);
    wt_sort_candidates();
    return static_cast<int>(wt.candidate_count);
}

static int wt_capacity_check(const char *archive_path, long long required) {
    long long free_bytes = 0;
    const long long reserve = 65536;
    if (required < 0) {
        return 0;
    }
    int capacity = wt_fs_get_free_bytes(archive_path, &free_bytes);
    if (capacity != WT_FS_CAPACITY_AVAILABLE) {
        return 1;
    }
    return free_bytes >= required + reserve;
}

static int wt_make_transaction_path(char *out, unsigned cap, const char *prefix, const char *kind, u32 id) {
    if (!copy_text_checked(out, cap, prefix) || !append_text_checked(out, cap, "/") ||
        !append_text_checked(out, cap, kind) || !append_text_checked(out, cap, "-") ||
        !append_u32_checked(out, cap, id)) {
        return 0;
    }
    return 1;
}
static int wt_choose_internal_target(const char *source_name, char *out, unsigned cap) {
    char clean[WT_FS_MAX_PATH], base[WT_FS_MAX_PATH];
    wt_sanitize_name(source_name, clean, WT_TARGET_NAME_MAX + 1);
    if (!wt_fs_join(base, sizeof(base), "extdata:/minecraftWorlds", clean)) {
        return 0;
    }
    int exists;
    if (!wt_fs_exists(base, &exists)) {
        copy_text_checked(out, cap, base);
        return 1;
    }
    /* a collision suffix has to fit inside the same component limit */
    wt_sanitize_name(source_name, clean, WT_TARGET_NAME_MAX - WT_TARGET_SUFFIX_MAX + 1);
    if (!wt_fs_join(base, sizeof(base), "extdata:/minecraftWorlds", clean)) {
        return 0;
    }
    for (unsigned int suffix = 2; suffix < 100; suffix++) {
        if (!copy_text_checked(out, cap, base) || !append_text_checked(out, cap, "-") ||
            !append_u32_checked(out, cap, suffix)) {
            return 0;
        }
        if (!wt_fs_exists(out, &exists)) {
            return 1;
        }
    }
    return 0;
}

static int wt_validate_staged_level(const char *path) {
    u32 level_data[SEAM_LevelData_size / sizeof(u32)];
    u32 level_path = 0;
    u32 scratch =
        0; /* Construct LevelData before parsing or destroying it, the reader appends level.dat and backups */
    reinterpret_cast<void *(*)(void *)>(SEAM_LevelData_ctor)(level_data);
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&level_path, path, &scratch);
    int result = reinterpret_cast<int (*)(u32 *, void *)>(SEAM_ExternalFileLevelStorage_readLevelDataFromFile)(
        &level_path, level_data);
    reinterpret_cast<ThisFn>(SEAM_LevelData_dtor)(level_data);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&level_path);
    return result != 0;
}

using WtCallbackTableGetFn = void *(*)(int);
using WtBackgroundWorkerSyncFn = void (*)(void *);
static int wt_sync_file_worker() {
    void *worker = reinterpret_cast<WtCallbackTableGetFn>(SEAM_FrameworkCallbackTable_getEntry)(1);
    /* the stock world-load path uses callback entry 1 to finish pending file
       work before opening the selected world's files */
    if (!worker) {
        return 0;
    }
    progress_trace("transfer", "save-worker-sync-begin", "", 0, 0, 0);
    progress_trace_flush();
    reinterpret_cast<WtBackgroundWorkerSyncFn>(SEAM_BackGroundWorker_sync)(worker);
    progress_trace("transfer", "save-worker-sync-complete", "", 0, 0, 0);
    progress_trace_flush();
    return 1;
}

static void wt_schedule_close() {
    void *chooser = wt.chooser;
    if (wt.closing) {
        return;
    }
    if (wt.phase == WT_PHASE_DONE && wt.completion_hold == 0) {
        /* leave time to read the completion message before closing the screen */
        wt.completion_hold = 90;
        return;
    }
    wt.closing = 1;
    if (chooser) {
        reinterpret_cast<void (*)(void *, int)>(SEAM_ScreenChooser_schedulePopScreen)(chooser, 1);
    }
}

static int wt_start_import_item() {
    char source[WT_FS_MAX_PATH], final_path[WT_FS_MAX_PATH];
    if (wt.candidate_index >= wt.candidate_count) {
        wt_set_message(wt_complete);
        wt_set_phase(WT_PHASE_DONE, "WT_PHASE_DONE");
        wt_schedule_close();
        return 1;
    }
    const char *name;
    name = wt.candidates[wt.candidate_index].name;
    if (!wt_fs_join(source, sizeof(source), "sdmc:/Minecraft 3DS/ImportedWorlds", name) ||
        !wt_choose_internal_target(name, final_path, sizeof(final_path)) ||
        !wt_make_transaction_path(wt.stage, sizeof(wt.stage), "extdata:/numc3ds-transfer", "import",
                                  ++wt.next_transaction)) {
        wt_set_message(wt_invalid);
        wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
        wt_schedule_close();
        return 0;
    }
    copy_text_checked(wt.public_source, sizeof(wt.public_source), source);
    copy_text_checked(wt.internal_source, sizeof(wt.internal_source), source);
    copy_text_checked(wt.final_path, sizeof(wt.final_path), final_path);
    zero(wt.backup, sizeof(wt.backup));
    wt_journal_reset(&wt.journal, WT_JOURNAL_IMPORT, wt.next_transaction);
    copy_text_checked(wt.journal.source, sizeof(wt.journal.source), source);
    copy_text_checked(wt.journal.staging, sizeof(wt.journal.staging), wt.stage);
    copy_text_checked(wt.journal.final_path, sizeof(wt.journal.final_path), final_path);
    if (!wt_journal_write(&wt.journal) ||
        !wt_walk_begin(&wt.walk, WT_WALK_METADATA, source, "", wt.operation == WT_JOURNAL_EXPORT)) {
        wt_set_message(wt_invalid);
        wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
        wt_schedule_close();
        return 0;
    }
    wt_set_phase(WT_PHASE_IMPORT_PREPARE, "WT_PHASE_IMPORT_PREPARE");
    wt_set_message(wt_verifying);
    return 1;
}

static void wt_remove_cleanup_candidate() {
    for (u32 i = 0; i < wt.candidate_count; i++) {
        char source[WT_FS_MAX_PATH];
        if (!wt_fs_join(source, sizeof(source), "sdmc:/Minecraft 3DS/ImportedWorlds", wt.candidates[i].name)) {
            continue;
        }
        if (streq(source, wt.cleanup_record.source)) {
            for (; i + 1 < wt.candidate_count; i++) {
                cp(&wt.candidates[i], &wt.candidates[i + 1], sizeof(wt.candidates[i]));
            }
            wt.candidate_count--;
            break;
        }
    }
}
static int wt_start_cleanup_retry() {
    if (!wt.cleanup_pending) {
        return 0;
    }
    if (!wt_validate_staged_level(wt.cleanup_record.final_path)) {
        wt_trace("Q8\n");
        wt.cleanup_pending = 0;
        wt_set_message(wt_cleanup);
        wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
        wt_schedule_close();
        return 0;
    }
    if (wt_fs_delete_tree(wt.cleanup_record.source)) {
        wt_trace("QA\n");
        wt.journal.cleanup_state = 0;
        wt_journal_clear(WT_JOURNAL_IMPORT);
        wt_remove_cleanup_candidate();
        wt_summary_invalidate();
        wt_set_message(wt_complete);
        wt.cleanup_pending = 0;
        wt_set_phase(WT_PHASE_DONE, "WT_PHASE_DONE");
        wt_schedule_close();
        return 1;
    }
    wt_trace("QB\n");
    wt.cleanup_pending = 0;
    wt_set_message(wt_cleanup);
    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
    wt_schedule_close();
    return 0;
}

static int wt_delete_import_stage() {
    if (!wt.stage[0]) {
        return 1;
    }
    return wt_fs_delete_tree(wt.stage);
}
static void wt_skip_import_item(const char *message) {
    if (!wt_delete_import_stage()) {
        wt.journal.phase = WT_JOURNAL_CLEANUP;
        wt.journal.cleanup_state = 1;
        wt_journal_write(&wt.journal);
        wt_set_message(wt_cleanup);
        wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
        wt_schedule_close();
        return;
    }
    wt_journal_clear(WT_JOURNAL_IMPORT);
    if (message) {
        wt_set_message(message);
    }
    wt.candidate_index++;
    wt_set_phase(WT_PHASE_IDLE, "WT_PHASE_IDLE");
}
static int wt_parse_import() {
    progress_trace("transfer", "parse-import", wt.stage, 0, 0, 0);
    progress_trace_flush();
    if (!wt_validate_staged_level(wt.stage)) {
        progress_trace("transfer", "parse-import-invalid", wt.stage, 0, 0, -1);
        progress_trace_flush();
        wt_skip_import_item(wt_invalid);
        return 0;
    }
    progress_trace("transfer", "parse-import-valid", wt.stage, 0, 0, 0);
    return 1;
}

static int wt_restore_export_backup() {
    if (!wt.backup[0] || !wt_fs_directory_exists(wt.backup)) {
        return 1;
    }
    int final_is_dir;
    if (wt.final_path[0] && wt_fs_exists(wt.final_path, &final_is_dir)) {
        if (!wt_fs_delete_tree(wt.final_path) && wt_fs_exists(wt.final_path, &final_is_dir)) {
            return 0;
        }
    }
    return wt_fs_rename(wt.backup, wt.final_path);
}
static void wt_fail_export(const char *message) {
    diagnostic_text("[Transfer] Export FAILED: ", message);
    wt_walk_abort(&wt.walk);
    world_pack_bundle_close(wt.packs);
    wt.packs = nullptr;
    int stage_clean = !wt.stage[0] || wt_fs_delete_tree(wt.stage);
    int restored = wt_restore_export_backup();
    if (restored && stage_clean) {
        wt_journal_clear(WT_JOURNAL_EXPORT);
    } else {
        wt.journal.phase = WT_JOURNAL_CLEANUP;
        wt.journal.cleanup_state = 1;
        wt_journal_write(&wt.journal);
    }
    wt_set_message(restored && stage_clean ? message : wt_cleanup);
    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
    wt_schedule_close();
    if (!wt.progress_screen) {
        wt.active = 0;
        wt_set_phase(WT_PHASE_IDLE, "WT_PHASE_IDLE");
        wt.closing = 0;
    }
}
static void wt_fail_import_after_commit(const char *message) {
    diagnostic_text("[Transfer] Import FAILED after commit: ", message);
    wt_walk_abort(&wt.walk);
    wt.journal.phase = WT_JOURNAL_CLEANUP;
    wt.journal.cleanup_state = 2;
    wt_journal_write(&wt.journal);
    int final_is_dir;
    if (wt_fs_exists(wt.final_path, &final_is_dir) && wt_fs_delete_tree(wt.final_path)) {
        wt_journal_clear(WT_JOURNAL_IMPORT);
    }
    wt_set_message(message);
    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
    wt_schedule_close();
}
static void wt_finalize_import();
static int wt_commit_import() {
    diagnostic_text("[Transfer] Committing import to storage: ", wt.final_path);
    if (!wt_parse_import()) {
        return 0;
    }
    wt_set_phase(WT_PHASE_IMPORT_COMMIT, "WT_PHASE_IMPORT_COMMIT");
    wt.journal.phase = WT_JOURNAL_COMMIT;
    wt_journal_write(&wt.journal);
    if (!wt_fs_rename(wt.stage, wt.final_path)) {
        wt_skip_import_item(wt_invalid);
        return 0;
    } /* staging has been read back against the copy fingerprint, Intra-archive rename preserves those verified
       bytes */
    wt_finalize_import();
    return 1;
}
static void wt_finalize_import() {
    wt.journal.phase = WT_JOURNAL_CLEANUP;
    wt.journal.cleanup_state = 1;
    wt_manifest_fingerprint_text(&wt.copied_manifest, wt.journal.source_fingerprint,
                                 sizeof(wt.journal.source_fingerprint));
    wt_journal_write(&wt.journal);
    if (!wt_fs_delete_tree(wt.public_source)) {
        wt_set_message(wt_cleanup);
        wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
        wt_schedule_close();
        return;
    }
    wt.journal.cleanup_state = 0;
    wt_journal_clear(WT_JOURNAL_IMPORT);
    wt_summary_invalidate();
    wt.imported_count++;
    wt.candidate_index++;
    wt_set_message(wt_complete);
    wt_set_phase(WT_PHASE_DONE, "WT_PHASE_DONE");
    wt_schedule_close();
    diagnostic_text("[Transfer] Import completed successfully: ", wt.final_path);
}

static int wt_start_export(void *screen) {
    char clean[WT_FS_MAX_PATH];
    if (!screen || wt.active) {
        return 0;
    }
    const char *world_id = wt_ui_world_id(screen);
    const char *display_name = wt_ui_world_display_name(screen);
    if (!world_id || !*world_id) {
        return 0;
    }
    if (!wt_fs_validate_relative(world_id) || !wt_sync_file_worker() || !wt_fs_ensure_public_roots()) {
        return 0;
    }
    if (!wt_fs_join(wt.internal_source, sizeof(wt.internal_source), "extdata:/minecraftWorlds", world_id) ||
        !wt_fs_directory_exists(wt.internal_source) || !world_pack_service_prepare_export(wt.internal_source)) {
        return 0;
    }
    wt_sanitize_name(display_name, clean, sizeof(clean));
    if (!wt_fs_join(wt.final_path, sizeof(wt.final_path), "sdmc:/Minecraft 3DS/ExportedWorlds", clean)) {
        return 0;
    }
    int is_dir;
    int exists = wt_fs_exists(wt.final_path, &is_dir);
    if (exists && !is_dir) {
        return 0;
    }
    if (exists && !wt.replace) {
        return 0;
    }
    void *game = ui_screen_game(screen);
    wt.chooser =
        game ? *reinterpret_cast<void **>(static_cast<u8 *>(game) + SEAM_MinecraftGame_screenChooserOffset) : nullptr;
    wt.operation = WT_JOURNAL_EXPORT;
    wt.active = 1;
    wt.closing = 0;
    wt.cancel_requested = 0;
    wt.pending_reopen = 0;
    wt.completion_hold = 0;
    wt.public_source[0] = 0;
    wt.backup[0] = 0;
    wt.next_transaction++;
    diagnostic_text("[Transfer] Export started for world: ", display_name);
    diagnostic_text("[Transfer]   Target path: ", wt.final_path);
    if (!wt_make_transaction_path(wt.stage, sizeof(wt.stage), "sdmc:/Minecraft 3DS/.numc3ds-transfer", "export",
                                  wt.next_transaction)) {
        wt.active = 0;
        return 0;
    }
    if (exists && wt.replace &&
        !wt_make_transaction_path(wt.backup, sizeof(wt.backup), "sdmc:/Minecraft 3DS/.numc3ds-transfer",
                                  "export-backup", wt.next_transaction)) {
        wt.active = 0;
        return 0;
    }
    wt_journal_reset(&wt.journal, WT_JOURNAL_EXPORT, wt.next_transaction);
    copy_text_checked(wt.journal.source, sizeof(wt.journal.source), wt.internal_source);
    copy_text_checked(wt.journal.staging, sizeof(wt.journal.staging), wt.stage);
    copy_text_checked(wt.journal.final_path, sizeof(wt.journal.final_path), wt.final_path);
    copy_text_checked(wt.journal.backup, sizeof(wt.journal.backup), wt.backup);
    if (!wt_journal_write(&wt.journal) ||
        !wt_walk_begin(&wt.walk, WT_WALK_METADATA, wt.internal_source, "", wt.operation == WT_JOURNAL_EXPORT)) {
        wt_fail_export(wt_invalid);
        return 0;
    }
    wt.walk.omit_resource_packs = 1;
    wt.packs = world_pack_bundle_begin(wt.internal_source, wt.stage);
    if (!wt.packs) {
        wt_fail_export(wt_invalid);
        return 0;
    }
    wt_set_phase(WT_PHASE_EXPORT_PREPARE, "WT_PHASE_EXPORT_PREPARE");
    wt_set_message(wt_verifying);
    if (!wt_ui_push_progress(wt.chooser, wt.operation, wt.message)) {
        wt_fail_export(wt_invalid);
        return 0;
    }
    return 1;
}

static void wt_finalize_export();
static int wt_commit_export() {
    diagnostic_text("[Transfer] Committing export to SD card...",
                    ""); /* the edit screen can be rebuilt while progress is open, resetting the UI-only replace flag
                            the transaction's backup path is the durable commit decision */
    if (wt.backup[0]) {
        if (!wt_fs_rename(wt.final_path, wt.backup)) {
            wt_fail_export(wt_invalid);
            return 0;
        }
        if (!wt_fs_rename(wt.stage, wt.final_path)) {
            wt_restore_export_backup();
            wt_fail_export(wt_invalid);
            return 0;
        }
    } else if (!wt_fs_rename(wt.stage, wt.final_path)) {
        wt_fail_export(wt_invalid);
        return 0;
    }
    wt.journal.phase = WT_JOURNAL_COMMIT;
    if (!wt_journal_write(&wt.journal)) {
        wt_fail_export(wt_invalid);
        return 0;
    }
    wt_finalize_export();
    return 1;
}
static void wt_finalize_export() {
    int cleanup_ok = 1;
    if (wt.backup[0] && !wt_fs_delete_tree(wt.backup)) {
        wt.journal.cleanup_state = 1;
        wt.journal.phase = WT_JOURNAL_CLEANUP;
        wt_journal_write(&wt.journal);
        wt_set_message(wt_cleanup);
        cleanup_ok = 0;
    } else {
        wt_journal_clear(WT_JOURNAL_EXPORT);
    }
    if (cleanup_ok) {
        wt_set_message(wt_complete);
    }
    wt_set_phase(WT_PHASE_DONE, "WT_PHASE_DONE");
    wt_schedule_close();
    diagnostic_text(
        cleanup_ok ? "[Transfer] Export completed successfully: " : "[Transfer] Export cleanup incomplete: ",
        wt.final_path);
    progress_trace_flush();
}

static void wt_cancel_now() {
    int stage_clean = 1;
    int backup_clean = 1;
    if (!wt.active || wt.phase == WT_PHASE_IMPORT_COMMIT || wt.phase == WT_PHASE_IMPORT_FINAL_VERIFY ||
        wt.phase == WT_PHASE_EXPORT_COMMIT || wt.phase == WT_PHASE_EXPORT_FINAL_VERIFY) {
        return;
    }
    wt_walk_abort(&wt.walk);
    world_pack_bundle_close(wt.packs);
    wt.packs = nullptr;
    if (wt.stage[0]) {
        stage_clean = wt_fs_delete_tree(wt.stage);
    }
    if (wt.operation == WT_JOURNAL_EXPORT) {
        backup_clean = wt_restore_export_backup();
    }
    if (wt.phase != WT_PHASE_IMPORT_CLEANUP_RETRY && stage_clean && backup_clean) {
        wt_journal_clear(wt.operation);
    } else if (wt.phase != WT_PHASE_IMPORT_CLEANUP_RETRY) {
        wt.journal.phase = WT_JOURNAL_CLEANUP;
        wt.journal.cleanup_state = 1;
        wt_journal_write(&wt.journal);
    }
    wt.cancel_requested = 0;
    wt_set_message(stage_clean && backup_clean ? wt_cancelled : wt_cleanup);
    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
    wt_schedule_close();
}

static void wt_tick_active() {
    int step;
    switch (wt.phase) {
        case WT_PHASE_IDLE:
            if (wt.operation == WT_JOURNAL_IMPORT) {
                if (wt.cleanup_pending) {
                    wt_start_cleanup_retry();
                } else {
                    wt_start_import_item();
                }
            } else {
                wt_set_phase(WT_PHASE_EXPORT_PREPARE, "WT_PHASE_EXPORT_PREPARE");
            }
            break;
        case WT_PHASE_IMPORT_PREPARE:
            step = wt_walk_step(&wt.walk);
            if (step < 0) {
                wt_skip_import_item(wt_invalid);
            } else if (step > 0) {
                wt_manifest_copy(&wt.prepared_manifest, &wt.walk.manifest);
                if (!wt_capacity_check("extdata:/minecraftWorlds", wt.prepared_manifest.bytes)) {
                    wt_skip_import_item(wt_capacity);
                    break;
                }
                wt_manifest_copy(&wt.journal.manifest, &wt.prepared_manifest);
                wt.journal.phase = WT_JOURNAL_COPY;
                wt_journal_write(&wt.journal);
                if (!wt_walk_begin(&wt.walk, WT_WALK_COPY, wt.public_source, wt.stage,
                                   wt.operation == WT_JOURNAL_EXPORT)) {
                    wt_set_message(wt_invalid);
                    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
                    wt_schedule_close();
                } else {
                    wt_set_phase(WT_PHASE_IMPORT_COPY, "WT_PHASE_IMPORT_COPY");
                    wt_set_message(wt_copying);
                }
            }
            break;
        case WT_PHASE_IMPORT_COPY:
            step = wt_walk_step(&wt.walk);
            if (step < 0) {
                if (wt.walk.error == 2) {
                    wt_skip_import_item(wt_invalid);
                } else {
                    wt_set_message(wt_invalid);
                    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
                    wt_schedule_close();
                }
            } else if (step > 0) {
                wt_manifest_copy(&wt.copied_manifest, &wt.walk.manifest);
                wt_manifest_copy(&wt.journal.manifest, &wt.copied_manifest);
                wt.journal.phase = WT_JOURNAL_VERIFY;
                wt_journal_write(&wt.journal);
                if (!wt_walk_begin(&wt.walk, WT_WALK_VERIFY_SOURCE, wt.public_source, wt.stage,
                                   wt.operation == WT_JOURNAL_EXPORT)) {
                    wt_set_message(wt_invalid);
                    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
                    wt_schedule_close();
                } else {
                    wt_set_phase(WT_PHASE_IMPORT_VERIFY_SOURCE, "WT_PHASE_IMPORT_VERIFY_SOURCE");
                    wt_set_message(wt_verifying);
                }
            }
            break;
        case WT_PHASE_IMPORT_VERIFY_SOURCE:
            step = wt_walk_step(&wt.walk);
            if (step < 0) {
                wt_set_message(wt_invalid);
                wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
                wt_schedule_close();
            } else if (step > 0) {
                if (!wt_manifest_equal(&wt.copied_manifest, &wt.walk.manifest)) {
                    wt_set_message(wt_invalid);
                    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
                    wt_schedule_close();
                } else if (!wt_walk_begin(&wt.walk, WT_WALK_TARGET, wt.stage, "", wt.operation == WT_JOURNAL_EXPORT)) {
                    wt_set_message(wt_invalid);
                    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
                    wt_schedule_close();
                } else {
                    wt_set_phase(WT_PHASE_IMPORT_VERIFY_TARGET, "WT_PHASE_IMPORT_VERIFY_TARGET");
                }
            }
            break;
        case WT_PHASE_IMPORT_VERIFY_TARGET:
            step = wt_walk_step(&wt.walk);
            if (step < 0) {
                wt_set_message(wt_invalid);
                wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
                wt_schedule_close();
            } else if (step > 0) {
                if (!wt_manifest_equal(&wt.copied_manifest, &wt.walk.manifest)) {
                    wt_set_message(wt_invalid);
                    wt_set_phase(WT_PHASE_FAILED, "WT_PHASE_FAILED");
                    wt_schedule_close();
                } else {
                    wt_set_phase(WT_PHASE_IMPORT_PARSE, "WT_PHASE_IMPORT_PARSE");
                    wt_set_message(wt_verifying);
                    wt_commit_import();
                }
            }
            break;
        case WT_PHASE_IMPORT_FINAL_VERIFY:
            step = wt_walk_step(&wt.walk);
            if (step < 0) {
                wt_fail_import_after_commit(wt_invalid);
            } else if (step > 0) {
                wt_finalize_import();
            }
            break;
        case WT_PHASE_EXPORT_PREPARE:
            step = wt_walk_step(&wt.walk);
            if (step < 0) {
                wt_fail_export(wt_invalid);
            } else if (step > 0) {
                wt_manifest_copy(&wt.prepared_manifest, &wt.walk.manifest);
                wt_set_phase(WT_PHASE_EXPORT_PACK_MEASURE, "WT_PHASE_EXPORT_PACK_MEASURE");
            }
            break;
        case WT_PHASE_EXPORT_PACK_MEASURE:
            step = world_pack_bundle_measure_step(wt.packs);
            if (step < 0) {
                wt_fail_export(wt_invalid);
            } else if (step > 0) {
                if (!wt_capacity_check("sdmc:/Minecraft 3DS/ExportedWorlds",
                                       wt.prepared_manifest.bytes + world_pack_bundle_bytes(wt.packs))) {
                    wt_fail_export(wt_capacity);
                    break;
                }
                wt_manifest_copy(&wt.journal.manifest, &wt.prepared_manifest);
                wt.journal.phase = WT_JOURNAL_COPY;
                wt_journal_write(&wt.journal);
                if (!wt_walk_begin(&wt.walk, WT_WALK_COPY, wt.internal_source, wt.stage,
                                   wt.operation == WT_JOURNAL_EXPORT)) {
                    wt_fail_export(wt_invalid);
                } else {
                    wt.walk.omit_resource_packs = 1;
                    wt_set_phase(WT_PHASE_EXPORT_COPY, "WT_PHASE_EXPORT_COPY");
                    wt_set_message(wt.replace ? wt_replacing : wt_exporting);
                }
            }
            break;
        case WT_PHASE_EXPORT_COPY:
            step = wt_walk_step(&wt.walk);
            if (step < 0) {
                wt_fail_export(wt_invalid);
            } else if (step > 0) {
                wt_manifest_copy(&wt.copied_manifest, &wt.walk.manifest);
                wt_set_phase(WT_PHASE_EXPORT_PACK_COPY, "WT_PHASE_EXPORT_PACK_COPY");
            }
            break;
        case WT_PHASE_EXPORT_PACK_COPY:
            step = world_pack_bundle_copy_step(wt.packs);
            if (step < 0) {
                wt_fail_export(wt_invalid);
            } else if (step > 0) {
                world_pack_bundle_close(wt.packs);
                wt.packs = nullptr;
                if (!wt_walk_begin(&wt.walk, WT_WALK_TARGET, wt.stage, "", 0)) {
                    wt_fail_export(wt_invalid);
                } else {
                    wt_set_phase(WT_PHASE_EXPORT_PACK_MANIFEST, "WT_PHASE_EXPORT_PACK_MANIFEST");
                }
            }
            break;
        case WT_PHASE_EXPORT_PACK_MANIFEST:
            step = wt_walk_step(&wt.walk);
            if (step < 0) {
                wt_fail_export(wt_invalid);
            } else if (step > 0) {
                wt_manifest_copy(&wt.copied_manifest, &wt.walk.manifest);
                wt_manifest_copy(&wt.journal.manifest, &wt.copied_manifest);
                wt_set_phase(WT_PHASE_EXPORT_COMMIT, "WT_PHASE_EXPORT_COMMIT");
                wt_set_message(wt.replace ? wt_replacing : wt_exporting);
                wt_commit_export();
            }
            break;
        default:
            break;
    }
}

static int wt_prepare_cleanup_receipt() {
    WtTransferJournalRecord record;
    wt.cleanup_pending = 0;
    zero(&wt.cleanup_record, sizeof(wt.cleanup_record));
    if (!wt_journal_read(WT_JOURNAL_IMPORT, &record) || record.cleanup_state != 1 || !record.source[0] ||
        !record.final_path[0]) {
        wt_trace("Q0\n");
        return 0;
    }
    int is_dir;
    if (!wt_fs_exists(record.final_path, &is_dir) || !is_dir) {
        wt_trace("Q2\n");
        return 0;
    }
    for (u32 i = 0; i < wt.candidate_count; i++) {
        char source[WT_FS_MAX_PATH];
        if (wt_fs_join(source, sizeof(source), "sdmc:/Minecraft 3DS/ImportedWorlds", wt.candidates[i].name) &&
            streq(source, record.source)) {
            cp(&wt.cleanup_record, &record, sizeof(record));
            wt.cleanup_pending = 1;
            wt_trace("Q3\n");
            return 1;
        }
    }
    wt_trace("Q4\n");
    return 0;
}
static void wt_on_world_selection_open(void *chooser, void *unused, int tab_index) {
    world_pack_service_bind_game(chooser ? *static_cast<void **>(chooser) : nullptr);
    if (wt.active) {
        return;
    }
    wt.chooser = chooser;
    wt.route_argument = unused;
    wt.tab_index = tab_index;
    if (wt_summary_vector_valid()) {
        unsigned cached = load_profile_now_ms();
        reinterpret_cast<void (*)(void *, void *, int)>(wt.route_hook.trampoline)(wt.chooser, wt.route_argument,
                                                                                  wt.tab_index);
        load_profile_mark("worldlist-native-cached", cached);
        return;
    }
    unsigned started = load_profile_now_ms();
    if (!wt_fs_mount_sdmc()) {
        reinterpret_cast<void (*)(void *, void *, int)>(wt.route_hook.trampoline)(wt.chooser, wt.route_argument,
                                                                                  wt.tab_index);
        return;
    }
    load_profile_mark("worldlist-mount", started);
    started = load_profile_now_ms();
    wt_journal_recover();
    load_profile_mark("worldlist-journal", started);
    started = load_profile_now_ms();
    int found = wt_scan_candidates();
    load_profile_mark("worldlist-scan", started);
    if (found <= 0) {
        started = load_profile_now_ms();
        reinterpret_cast<void (*)(void *, void *, int)>(wt.route_hook.trampoline)(wt.chooser, wt.route_argument,
                                                                                  wt.tab_index);
        load_profile_mark("worldlist-native", started);
        return;
    }
    wt_journal_recover();
    wt.operation = WT_JOURNAL_IMPORT;
    wt.active = 1;
    wt.closing = 0;
    wt.cancel_requested = 0;
    wt.pending_reopen = 1;
    wt.completion_hold = 0;
    wt.replace = 0;
    wt.replace_armed = 0;
    wt.candidate_index = 0;
    wt.imported_count = 0;
    wt.next_transaction++;
    wt_set_message(wt_importing);
    wt_prepare_cleanup_receipt();
    if (!wt_ui_push_progress(wt.chooser, wt.operation, wt.message)) {
        wt.active = 0;
        reinterpret_cast<void (*)(void *, void *, int)>(wt.route_hook.trampoline)(wt.chooser, wt.route_argument,
                                                                                  wt.tab_index);
        return;
    }
    wt_set_phase(WT_PHASE_IDLE, "WT_PHASE_IDLE");
}

int world_transfer_install_hook() {
    wt_runtime = &wt_storage;
    zero(wt_runtime, sizeof(*wt_runtime));
    if (!world_summary_hooks_install()) {
        diagnostic_message(DIAGNOSTIC_TRANSFER_SUMMARY_OPTIMIZATIONS_DISABLED);
    }
    wt.route_hook.target = SEAM_WorldSelection_openExisting;
    wt.route_hook.replacement = reinterpret_cast<u32>(wt_on_world_selection_open);
    wt.route_hook.expected[0] = 0xE92D4FF0u;
    wt.route_hook.expected[1] = 0xE24DD03Cu;
    if (s->host.install_hook(&wt.route_hook)) {
        world_summary_hooks_remove();
        diagnostic_message(DIAGNOSTIC_TRANSFER_WORLD_LIST_HOOK_FAILED);
        wt_runtime = nullptr;
        return -20;
    }
    if (wt_thumbnail_install_ui_hooks()) {
        diagnostic_message(DIAGNOSTIC_TRANSFER_WORLD_THUMBNAILS_DISABLED);
    }
    return 0;
}

void world_transfer_remove_hooks() {
    if (!wt_runtime) {
        return;
    }
    wt_thumbnail_remove_ui_hooks();
    if (wt.route_hook.trampoline) {
        s->host.remove_hook(&wt.route_hook);
    }
    zero(&wt.route_hook, sizeof(wt.route_hook));
    world_summary_hooks_remove();
    wt_summary_invalidate();
    wt_ui_reset(&wt.ui);
    wt_runtime = nullptr;
}

void world_transfer_edit_setup(void *screen) {
    if (!wt_runtime || !screen) {
        return;
    }
    wt.replace = 0;
    wt.replace_armed = 0;
    wt_ui_edit_setup(&wt.ui, screen);
}

void world_transfer_edit_closed(void *screen) {
    if (wt_runtime && wt.ui.edit_controls.screen == screen) {
        wt_ui_reset(&wt.ui);
    }
}

static void wt_export_confirmed(void *context, UiWarningDialogChoice choice) {
    if (!wt_runtime || wt.ui.edit_controls.screen != context) {
        return;
    }
    wt.ui.export_prompt = nullptr;
    if (choice == UI_WARNING_YES && !wt.active) {
        wt.replace = wt.ui.export_replace;
        wt_start_export(context);
    }
}

int world_transfer_edit_pressed(void *screen, void *event) {
    return wt_runtime && screen == wt.ui.edit_controls.screen && ui_controls_dispatch(&wt.ui.edit_controls, event);
}

void world_transfer_request_export(void *screen) {
    if (!wt_runtime || screen != wt.ui.edit_controls.screen || wt.active || wt.ui.export_prompt) {
        return;
    }
    const char *display = wt_ui_world_display_name(screen);
    char clean[WT_FS_MAX_PATH], destination[WT_FS_MAX_PATH];
    int is_dir = 0;
    wt_sanitize_name(display, clean, sizeof(clean));
    if (!wt_fs_join(destination, sizeof(destination), "sdmc:/Minecraft 3DS/ExportedWorlds", clean)) {
        return;
    }
    int replace = wt_fs_exists(destination, &is_dir) && is_dir;
    wt_ui_confirm_export(&wt.ui, screen, replace, wt_export_confirmed);
}

void world_transfer_tick(void *screen) {
    if (!wt.active) {
        return;
    }
    if (wt.progress_screen != screen) {
        wt_trace("Q5\n");
        wt.progress_screen = screen;
    }
    if (wt.cancel_requested) {
        wt_cancel_now();
    }
    if (wt.phase == WT_PHASE_DONE && wt.completion_hold > 0) {
        if (--wt.completion_hold == 0) {
            wt.completion_hold = -1;
            wt_schedule_close();
        }
        return;
    }
    /* bound transfer work per update, each file step reads at most 4 KiB */
    for (unsigned int step = 0; step < WT_STEPS_PER_TICK && wt.active && !wt.closing; step++) {
        wt_tick_active();
    }
}
void world_transfer_cancel() {
    if (!wt.active) {
        return;
    }
    if (wt.phase == WT_PHASE_IMPORT_COMMIT || wt.phase == WT_PHASE_IMPORT_FINAL_VERIFY ||
        wt.phase == WT_PHASE_EXPORT_COMMIT || wt.phase == WT_PHASE_EXPORT_FINAL_VERIFY) {
        return;
    }
    wt.cancel_requested = 1;
}
int world_transfer_is_active() {
    return wt.active != 0;
}
const char *world_transfer_progress_message() {
    return wt.message;
}
static float wt_progress_ratio(unsigned long long done, unsigned long long total) {
    while (total > 0x00FFFFFFu) {
        done >>= 1;
        total >>= 1;
    }
    if (!total) {
        return 0.0f;
    }
    if (done > total) {
        done = total;
    }
    return static_cast<float>(static_cast<u32>(done)) / static_cast<float>(static_cast<u32>(total));
}
float world_transfer_progress_percent() {
    unsigned long long total = static_cast<unsigned long long>(wt.prepared_manifest.bytes),
                       done = static_cast<unsigned long long>(wt.walk.manifest.bytes);
    if (wt.walk.file.active && wt.walk.file.offset > 0) {
        done += static_cast<unsigned long long>(wt.walk.file.offset);
    }
    float ratio = wt_progress_ratio(done, total);
    switch (wt.phase) {
        case WT_PHASE_IMPORT_PREPARE:
        case WT_PHASE_EXPORT_PREPARE:
        case WT_PHASE_EXPORT_PACK_MEASURE:
            return 0.0f;
        case WT_PHASE_IMPORT_COPY:
            return 5.0f + ratio * 65.0f;
        case WT_PHASE_IMPORT_VERIFY_TARGET:
            return 70.0f + ratio * 25.0f;
        case WT_PHASE_IMPORT_PARSE:
            return 97.0f;
        case WT_PHASE_IMPORT_COMMIT:
        case WT_PHASE_IMPORT_FINAL_VERIFY:
        case WT_PHASE_IMPORT_CLEANUP:
            return 99.0f;
        case WT_PHASE_EXPORT_COPY:
            return 5.0f + ratio * 65.0f;
        case WT_PHASE_EXPORT_PACK_COPY:
            return 75.0f;
        case WT_PHASE_EXPORT_PACK_MANIFEST:
            return 95.0f;
        case WT_PHASE_EXPORT_COMMIT:
            return 99.0f;
        case WT_PHASE_DONE:
            return 100.0f;
        default:
            return 0.0f;
    }
}
void world_transfer_summary_invalidate() {
    wt_summary_invalidate();
}

int world_transfer_on_progress_destroy(void *screen) {
    int reopen = 0;
    void *button = wt_export_button();
    if (wt.progress_screen == screen) {
        wt.progress_screen = nullptr;
        wt.cancel_button = nullptr;
        if (wt.operation == WT_JOURNAL_EXPORT && button) {
            wt_ui_set_export_label(&wt.ui, 0);
            wt.replace = 0;
            wt.replace_armed = 0;
        }
        if (wt.pending_reopen) {
            reopen = 1;
            wt.pending_reopen = 0;
        } else if (wt.phase == WT_PHASE_DONE || wt.phase == WT_PHASE_FAILED) {
            wt.active = 0;
            wt_set_phase(WT_PHASE_IDLE, "WT_PHASE_IDLE");
            wt.closing = 0;
        }
    }
    return reopen;
}
void world_transfer_reopen_after_progress() {
    if (wt.route_hook.trampoline && wt.chooser) {
        reinterpret_cast<void (*)(void *, void *, int)>(wt.route_hook.trampoline)(wt.chooser, nullptr, wt.tab_index);
    }
    wt.chooser = nullptr;
    wt.active = 0;
    wt_set_phase(WT_PHASE_IDLE, "WT_PHASE_IDLE");
    wt.closing = 0;
    wt.cancel_requested = 0;
}

const char *world_transfer_cleanup_path() {
    return wt_runtime && wt.cleanup_pending && wt.cleanup_record.final_path[0] ? wt.cleanup_record.final_path : nullptr;
}
