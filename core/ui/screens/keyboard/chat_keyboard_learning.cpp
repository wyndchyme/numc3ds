#include "ui_heap.h"
#include "chat_keyboard_internal.h"
#include "world_transfer/world_transfer_fs.h"
#include "resourcepack/pack_work.h"

constinit static int loaded{};
constinit static int requested{};
constinit static unsigned retry_after{};
constinit static PackWork pending{};
constinit static struct {
    void *data;
    unsigned bytes, revision;
} snapshot{};

static const char *learning_path() {
    return "sdmc:/Minecraft 3DS/keyboard/japanese.bin";
}
void chat_keyboard_learning_load() {
    void *engine = chat_keyboard_ime();
    if (loaded || !engine) {
        return;
    }
    loaded = 1;
    WtFsFile file;
    u32 read = 0;
    long long size;
    if (!wt_fs_file_size(learning_path(), &size) || size < 20 || size > 840020) {
        return;
    }
    void *data = ui_heap_alloc(static_cast<u32>(size));
    if (!data) {
        return;
    }
    if (wt_fs_open_file(learning_path(), 0, &file)) {
        if (wt_fs_read(&file, 0, data, static_cast<u32>(size), &read) && read == static_cast<u32>(size)) {
            ime_japanese_history_import(engine, data, read);
        }
        wt_fs_close_file(&file);
    }
    ui_heap_free(data);
}

static int write_snapshot(void *) {
    if (!wt_fs_mkdirs("sdmc:/Minecraft 3DS/keyboard")) {
        return -1;
    }
    WtFsFile file;
    u32 written = 0;
    char temporary[128];
    copy_text(temporary, learning_path(), 120);
    unsigned n = text_len(temporary);
    copy_text(temporary + n, ".tmp", sizeof(temporary) - n - 1);
    wt_fs_delete_file(temporary);
    if (!wt_fs_create_file(temporary, snapshot.bytes) || !wt_fs_open_file(temporary, 1, &file)) {
        return -1;
    }
    int ok = wt_fs_write(&file, 0, snapshot.data, snapshot.bytes, &written) && written == snapshot.bytes;
    wt_fs_close_file(&file);
    if (!ok) {
        return -1;
    }
    wt_fs_delete_file(learning_path());
    return wt_fs_rename(temporary, learning_path()) ? 1 : -1;
}
void chat_keyboard_learning_tick() {
    if (!requested && !snapshot.data) {
        return;
    }
    if (retry_after && static_cast<int>(chat_keyboard_time() - retry_after) < 0) {
        return;
    }
    retry_after = 0;
    void *engine = chat_keyboard_ime();
    if (!engine) {
        return;
    }
    if (!snapshot.data) {
        if (!ime_japanese_history_dirty(engine)) {
            requested = 0;
            return;
        }
        unsigned capacity = ime_japanese_history_bytes(engine);
        snapshot.data = ui_heap_alloc(capacity);
        if (!snapshot.data) {
            retry_after = chat_keyboard_time() + 2000;
            return;
        }
        int size = ime_japanese_history_export(engine, snapshot.data, capacity);
        if (size < 0) {
            ui_heap_free(snapshot.data);
            snapshot.data = nullptr;
            return;
        }
        snapshot.bytes = static_cast<unsigned>(size);
        snapshot.revision = ime_japanese_history_revision(engine);
    }
    /* workers consume an immutable export of learned IME data */
    int result = pack_work_poll(&pending, write_snapshot, nullptr);
    if (!result) {
        return;
    }
    if (result > 0 && snapshot.revision == ime_japanese_history_revision(engine)) {
        ime_japanese_history_saved(engine);
    }
    ui_heap_free(snapshot.data);
    snapshot.data = nullptr;
    if (result < 0) {
        retry_after = chat_keyboard_time() + 2000;
    }
}
void chat_keyboard_learning_save() {
    void *engine = chat_keyboard_ime();
    if (!engine) {
        return;
    }
    if (!ime_japanese_history_dirty(engine)) {
        return;
    }
    requested = 1;
    chat_keyboard_learning_tick();
}
