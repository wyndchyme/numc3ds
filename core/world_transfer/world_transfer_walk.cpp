#include "world_transfer_walk.h"
#include "../util/string_util.h"
#include "../../diagnostics/progress_trace.h"

static int walk_starts_with(const char *text, const char *prefix) {
    unsigned i = 0;
    if (!text || !prefix) {
        return 0;
    }
    while (prefix[i]) {
        if (text[i] != prefix[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}
static int walk_ends_with(const char *text, const char *suffix) {
    unsigned length = text_len(text);
    unsigned suffix_length = text_len(suffix);
    if (suffix_length > length) {
        return 0;
    }
    return streq(text + length - suffix_length, suffix);
}
static int walk_is_sparse_fixed_slot_file(const char *relative) {
    return walk_starts_with(relative, "db/") && (walk_ends_with(relative, ".vdb") || walk_ends_with(relative, ".cdb"));
}
static int wt_walk_push(WtWalk *walk, const char *source, const char *target, const char *relative) {
    if (walk->depth >= WT_MAX_WALK_DEPTH) {
        return 0;
    }
    WtWalkFrame *frame = &walk->frames[walk->depth];
    zero(frame, sizeof(*frame));
    if (!wt_fs_copy_text(frame->source, sizeof(frame->source), source) ||
        !wt_fs_copy_text(frame->target, sizeof(frame->target), target) ||
        !wt_fs_copy_text(frame->relative, sizeof(frame->relative), relative)) {
        return 0;
    }
    if (!wt_fs_open_directory(source, &frame->directory)) {
        return 0;
    }
    /* only opened directories belong to the stack and need closing during rollback */
    walk->depth++;
    return 1;
}
static void wt_walk_pop(WtWalk *walk) {
    if (walk->depth) {
        WtWalkFrame *frame = &walk->frames[walk->depth - 1];
        wt_fs_close_directory(&frame->directory);
        walk->depth--;
    }
}
static void wt_walk_close_file(WtWalk *walk) {
    if (walk->file.source.handle) {
        wt_fs_close_file(&walk->file.source);
    }
    if (walk->file.target.handle) {
        wt_fs_close_file(&walk->file.target);
    }
    zero(&walk->file, sizeof(walk->file));
}
void wt_walk_abort(WtWalk *walk) {
    while (walk->depth) {
        wt_walk_pop(walk);
    }
    wt_walk_close_file(walk);
    walk->active = 0;
}

int wt_walk_begin(WtWalk *walk, int mode, const char *source, const char *target, int allow_unwritten_source) {
    int is_dir;
    wt_walk_abort(walk);
    zero(walk, sizeof(*walk));
    walk->mode = mode;
    walk->allow_unwritten_source = allow_unwritten_source;
    walk->active = 1;
    wt_manifest_reset(&walk->manifest);
    if (!wt_fs_copy_text(walk->root_source, sizeof(walk->root_source), source) ||
        !wt_fs_copy_text(walk->root_target, sizeof(walk->root_target), target)) {
        walk->active = 0;
        return 0;
    }
    /* create the root before opening its first file and require it during read-back */
    if (mode == WT_WALK_COPY) {
        if (!wt_fs_exists(target, &is_dir)) {
            if (!wt_fs_create_directory(target)) {
                walk->active = 0;
                return 0;
            }
        } else if (!is_dir) {
            walk->active = 0;
            return 0;
        }
    } else if (mode == WT_WALK_VERIFY_SOURCE || mode == WT_WALK_FINAL) {
        if (!wt_fs_directory_exists(target)) {
            walk->active = 0;
            return 0;
        }
    }
    if (!wt_walk_push(walk, source, target, "")) {
        walk->active = 0;
        return 0;
    }
    return 1;
}
static int wt_walk_is_import_lock(const char *name) {
    return streq(name, "import_lock");
}

static int wt_walk_load(WtWalk *walk, WtWalkFrame *frame) {
    char name[WT_FS_MAX_PATH];
    if (frame->loaded) {
        return 1;
    }
    int count;
    if (!wt_fs_read_directory(&frame->directory, frame->entries, WT_FS_DIRECTORY_BATCH, &count)) {
        return 0;
    }
    if (count == 0) {
        frame->count = 0;
        frame->loaded = 1;
        return 1;
    }
    frame->count = count;
    frame->index = 0;
    frame->loaded = 1;
    for (int i = 0; i < count; i++) {
        if (!wt_fs_entry_name_utf8(&frame->entries[i], name, sizeof(name))) {
            return 0;
        }
        if (wt_walk_is_import_lock(name)) {
            walk->error = 2;
            return 0;
        }
    }
    return 1;
}

static int wt_walk_begin_file(WtWalk *walk, WtWalkFrame *frame, const char *name) {
    WtWalkFile *file = &walk->file;
    char source[WT_FS_MAX_PATH], target[WT_FS_MAX_PATH], relative[WT_FS_MAX_PATH];
    if (!wt_fs_join(source, sizeof(source), frame->source, name) ||
        !wt_fs_join(relative, sizeof(relative), frame->relative, name)) {
        return 0;
    }
    long long size;
    if (!wt_fs_file_size(source, &size) || size < 0) {
        return 0;
    }
    if (walk->mode == WT_WALK_METADATA) {
        wt_manifest_add_file(&walk->manifest, relative, size, 0);
        return 1;
    }
    if (walk->mode == WT_WALK_TARGET) {
        if (!wt_fs_copy_text(target, sizeof(target), source)) {
            return 0;
        }
    } else if (!wt_fs_join(target, sizeof(target), frame->target, name)) {
        return 0;
    }
    zero(file, sizeof(*file));
    file->mode = walk->mode;
    file->size = size;
    file->source_hash = 2166136261u;
    file->target_hash = 2166136261u;
    if (!wt_fs_copy_text(file->source_path, sizeof(file->source_path), source) ||
        !wt_fs_copy_text(file->target_path, sizeof(file->target_path), target) ||
        !wt_fs_copy_text(file->relative, sizeof(file->relative), relative)) {
        return 0;
    }
    if (!wt_fs_open_file(source, 0, &file->source)) {
        return 0;
    }
    if (walk->mode == WT_WALK_COPY) {
        if (!wt_fs_create_file(target, size) || !wt_fs_open_file(target, 1, &file->target)) {
            wt_walk_close_file(walk);
            return 0;
        }
    } else if (walk->mode == WT_WALK_VERIFY_SOURCE || walk->mode == WT_WALK_FINAL) {
        if (!wt_fs_open_file(target, 0, &file->target)) {
            wt_walk_close_file(walk);
            return 0;
        }
    }
    progress_trace("transfer", "file-source", file->source_path, 0, file->size, 0);
    progress_trace("transfer", "file-target", file->target_path, 0, file->size, 0);
    progress_trace_flush();
    file->active = 1;
    return 1;
}

static int wt_walk_finish_file(WtWalk *walk) {
    WtWalkFile *file = &walk->file;
    if (file->mode == WT_WALK_COPY && !wt_fs_flush(&file->target)) {
        return 0;
    }
    progress_trace("transfer", "file-complete", file->relative, file->source_hash, file->size, 0);
    if (walk->mode == WT_WALK_COPY || walk->mode == WT_WALK_VERIFY_SOURCE || walk->mode == WT_WALK_FINAL ||
        walk->mode == WT_WALK_TARGET) {
        wt_manifest_add_file(&walk->manifest, file->relative, file->size, file->source_hash);
    }
    wt_walk_close_file(walk);
    return 1;
}
static int wt_walk_file_step(WtWalk *walk) {
    WtWalkFile *file = &walk->file;
    long long remaining_bytes = file->size - file->offset;
    u32 source_bytes = 0;
    u32 target_bytes = 0;
    int source_ok;
    if (remaining_bytes == 0) {
        return wt_walk_finish_file(walk);
    }
    if (remaining_bytes < 0) {
        return 0;
    }
    u32 requested_bytes = remaining_bytes > static_cast<int>(WT_IO_CHUNK) ? static_cast<int>(WT_IO_CHUNK)
                                                                          : static_cast<u32>(remaining_bytes);
    if (walk->allow_unwritten_source && file->mode == WT_WALK_COPY && walk_is_sparse_fixed_slot_file(file->relative)) {
        source_ok = wt_fs_read_unwritten_as_zero(&file->source, file->offset, walk->source_buffer, requested_bytes,
                                                 &source_bytes);
    } else {
        source_ok = wt_fs_read(&file->source, file->offset, walk->source_buffer, requested_bytes, &source_bytes);
    }
    if (!source_ok || source_bytes != requested_bytes) {
        return 0;
    }
    if (file->mode == WT_WALK_COPY) {
        if (!wt_fs_write_unflushed(&file->target, file->offset, walk->source_buffer, requested_bytes, &target_bytes) ||
            target_bytes != requested_bytes) {
            return 0;
        }
        file->source_hash = wt_manifest_bytes_hash(file->source_hash, walk->source_buffer, requested_bytes);
    } else if (file->mode == WT_WALK_VERIFY_SOURCE || file->mode == WT_WALK_FINAL) {
        if (!wt_fs_read(&file->target, file->offset, walk->target_buffer, requested_bytes, &target_bytes) ||
            target_bytes != requested_bytes) {
            return 0;
        }
        for (u32 byte_index = 0; byte_index < requested_bytes; byte_index++) {
            if (walk->source_buffer[byte_index] != walk->target_buffer[byte_index]) {
                progress_trace("transfer", "verify-mismatch", file->relative, file->offset + byte_index, 1, -1);
                return 0;
            }
        }
        file->source_hash = wt_manifest_bytes_hash(file->source_hash, walk->source_buffer, requested_bytes);
        file->target_hash = wt_manifest_bytes_hash(file->target_hash, walk->target_buffer, requested_bytes);
    } else {
        file->source_hash = wt_manifest_bytes_hash(file->source_hash, walk->source_buffer, requested_bytes);
    }
    file->offset += requested_bytes;
    if (file->offset >= file->size) {
        return wt_walk_finish_file(walk);
    }
    return 1;
}

/* returns 1 when the tree is complete, 0 when more bounded work is needed,
 * and -1 on a hard filesystem/content error */
int wt_walk_step(WtWalk *walk) {
    char name[WT_FS_MAX_PATH], child_source[WT_FS_MAX_PATH], child_target[WT_FS_MAX_PATH],
        child_relative[WT_FS_MAX_PATH];
    if (!walk->active) {
        return -1;
    }
    if (walk->file.active) {
        if (!wt_walk_file_step(walk)) {
            progress_trace("transfer", "file-step-failed", walk->file.source_path, walk->file.offset, walk->file.size,
                           -1);
            walk->error = 1;
            return -1;
        }
        return walk->active ? 0 : 1;
    }
    if (walk->depth == 0) {
        walk->active = 0;
        return 1;
    }
    WtWalkFrame *frame = &walk->frames[walk->depth - 1];
    if (!wt_walk_load(walk, frame)) {
        walk->error = 1;
        return -1;
    }
    if (frame->count == 0) {
        wt_walk_pop(walk);
        if (walk->depth == 0) {
            walk->active = 0;
            return 1;
        }
        return 0;
    }
    if (frame->index >= frame->count) {
        frame->loaded = 0;
        frame->count = 0;
        return 0;
    }
    WtFsDirectoryEntry *entry = &frame->entries[frame->index++];
    if (!wt_fs_entry_name_utf8(entry, name, sizeof(name)) || !wt_fs_validate_relative(name)) {
        walk->error = 2;
        return -1;
    }
    if (walk->omit_resource_packs && !frame->relative[0] &&
        (streq(name, "resource_packs") || streq(name, "behavior_packs"))) {
        return 0;
    }
    if (!wt_fs_join(child_source, sizeof(child_source), frame->source, name) ||
        !wt_fs_join(child_relative, sizeof(child_relative), frame->relative, name)) {
        return -1;
    }
    if (wt_fs_entry_is_directory(entry)) {
        if (walk->mode == WT_WALK_COPY) {
            if (!wt_fs_join(child_target, sizeof(child_target), frame->target, name)) {
                return -1;
            }
            if (!wt_fs_create_directory(child_target) && !wt_fs_directory_exists(child_target)) {
                return -1;
            }
        } else if (walk->mode == WT_WALK_VERIFY_SOURCE || walk->mode == WT_WALK_FINAL) {
            if (!wt_fs_join(child_target, sizeof(child_target), frame->target, name) ||
                !wt_fs_directory_exists(child_target)) {
                return -1;
            }
        } else {
            child_target[0] = 0;
        }
        wt_manifest_add_directory(&walk->manifest, child_relative);
        if (!wt_walk_push(walk, child_source, child_target, child_relative)) {
            walk->error = 1;
            return -1;
        }
        return 0;
    }
    if (!wt_walk_begin_file(walk, frame, name)) {
        walk->error = 1;
        return -1;
    }
    return 0;
}
