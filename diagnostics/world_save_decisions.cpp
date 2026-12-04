#include "world/storage/storage_views.h"
#include "game_views.h"
#include "world_save_decisions.h"
#include "network_debug.h"
#include "../core/seams.h"

enum {
    LEVEL_DATA_FILE_VERSION = 0x28,
};

static const char *const block_names[SAVE_BLOCK_COUNT] = {"no_storage", "corrupt"};
constinit static u32 written{}, write_failed{}, unsaved{};
constinit static u32 blocked[SAVE_BLOCK_COUNT]{};
constinit static int block_reported[SAVE_BLOCK_COUNT]{};

void save_decision_metadata_read(const char *directory, int read_result, unsigned version, int valid) {
    if (net_log_open(NET_LOG_INFO, "save", valid ? "metadata_read" : "metadata_read_failed")) {
        net_log_text("dir", directory);
        net_log_flag("read", read_result);
        net_log_hex("version", version);
        net_log_close();
    }
}

void save_decision_metadata_commit(const char *directory, unsigned previous, int write_ok, unsigned operation_state) {
    int ok = write_ok && !operation_state;
    if (net_log_open(NET_LOG_INFO, "save", ok ? "metadata_commit" : "metadata_commit_failed")) {
        net_log_text("dir", directory);
        net_log_hex("previous", previous);
        net_log_flag("write", write_ok);
        net_log_dec("file_op_state", operation_state);
        net_log_close();
    }
}

void save_decision_mark_corrupt(const char *reason, int has_position, int x, int z, unsigned dimension) {
    if (net_log_open(NET_LOG_INFO, "save", "storage_marked_corrupt")) {
        net_log_text("reason", reason);
        if (has_position) {
            net_log_signed("x", x);
            net_log_signed("z", z);
            net_log_dec("dim", dimension);
        }
        net_log_close();
    }
}

void save_decision_record(int blocked_reason) {
    if (blocked_reason < 0 || blocked_reason >= SAVE_BLOCK_COUNT) {
        return;
    }
    ++blocked[blocked_reason];
    if (!block_reported[blocked_reason] && net_log_open(NET_LOG_INFO, "save", "record_blocked")) {
        block_reported[blocked_reason] = 1;
        net_log_text("reason", block_names[blocked_reason]);
        net_log_close();
    }
}

void save_decision_record_result(int ok) {
    if (ok) {
        ++written;
    } else {
        ++write_failed;
    }
}

void save_decision_unsaved() {
    ++unsaved;
}

void save_decision_summary(const char *phase, void *level) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    void *storage = level ? reinterpret_cast<void *(*)(void *)>(SEAM_Level_getLevelStorage)(level) : nullptr;
    if (!net_log_open(NET_LOG_INFO, "save", "summary")) {
        return;
    }
    net_log_text("phase", phase);
    net_log_dec("marked_unsaved", unsaved);
    net_log_dec("written", written);
    net_log_dec("write_failed", write_failed);
    for (int i = 0; i < SAVE_BLOCK_COUNT; i++) {
        net_log_dec(block_names[i], blocked[i]);
    }
    net_log_flag("storage", storage != nullptr);
    if (storage) {
        net_log_flag("corrupt", *const_cast<const u8 *>(&static_cast<LevelStorageView *>(storage)->corrupt) == 1);
        net_log_native_text("dir", reinterpret_cast<const u8 *>(&static_cast<LevelStorageView *>(storage)->directory));
        net_log_hex("metadata_version", *reinterpret_cast<const u32 *>(
                                            reinterpret_cast<const u8 *>(&static_cast<LevelView *>(level)->data) +
                                            LEVEL_DATA_FILE_VERSION));
    }
    net_log_close();
    unsaved = written = write_failed = 0;
    for (int i = 0; i < SAVE_BLOCK_COUNT; i++) {
        blocked[i] = 0;
        block_reported[i] = 0;
    }
}
