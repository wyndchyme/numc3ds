#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_native_prepare.h"
#include "pack_native_digest.h"
#include "pack_prepared_cache.h"
#include "pack_binary_json.h"
#include "pack_json_inputs.h"
#include "pack_native_geometry.h"
#include "pack_manifest.h"
#include "../pack_work.h"
#include "../resource_pack_discovery.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

enum {
    NATIVE_DEPTH_LIMIT = 16,
    NATIVE_FILE_LIMIT = 8192,
    NATIVE_TEXTURE_LIMIT = 4096,
    NATIVE_INPUT_LIMIT = 8 * 1024 * 1024,
    NATIVE_PREPARE_REVISION = 3,
    NATIVE_DIRECTORY_BATCH = 16
};

struct NativeDirectory {
    WtFsDirectory handle;
    char path[WT_FS_MAX_PATH];
    WtFsDirectoryEntry entries[NATIVE_DIRECTORY_BATCH];
    int count, next;
};

struct NativePreparation {
    NativeInput *inputs;
    u32 input_count;
    u32 texture_count;
    u32 prefix_length;
    NativeDirectory directories[NATIVE_DEPTH_LIMIT];
    u32 depth;
    PackNativeInventory inventory;
    u32 inventory_capacity;
    int collect_inventory;
};

static int native_failure(const char *operation, const char *path) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_native_prepare_native_prepare_failed(operation, path));
    return 0;
}

static int suffix(const char *path, const char *ending) {
    u32 length = text_len(path);
    u32 end_length = text_len(ending);
    if (length < end_length) {
        return 0;
    }
    path += length - end_length;
    for (u32 index = 0; index < end_length; index++) {
        char character = path[index];
        if (character >= 'A' && character <= 'Z') {
            character += 'a' - 'A';
        }
        if (character != ending[index]) {
            return 0;
        }
    }
    return 1;
}

static int compare_path(const char *left, const char *right) {
    while (*left && *left == *right) {
        left++;
        right++;
    }
    return static_cast<u8>(*left) - static_cast<u8>(*right);
}

static NativeInput *sort_inputs(NativeInput *inputs, u32 prefix_length) {
    if (!inputs || !inputs->next) {
        return inputs;
    }
    NativeInput *middle = inputs;
    NativeInput *fast = inputs->next;
    while (fast && fast->next) {
        middle = middle->next;
        fast = fast->next->next;
    }
    NativeInput *right = middle->next;
    middle->next = nullptr;
    NativeInput *left = sort_inputs(inputs, prefix_length);
    right = sort_inputs(right, prefix_length);
    NativeInput *result = nullptr;
    NativeInput **tail = &result;
    while (left && right) {
        NativeInput **next =
            compare_path(left->path + prefix_length, right->path + prefix_length) <= 0 ? &left : &right;
        *tail = *next;
        *next = (*next)->next;
        tail = &(*tail)->next;
    }
    *tail = left ? left : right;
    return result;
}

static int inventory_add(NativePreparation *preparation, const char *path, u64 bytes) {
    PackNativeInventory *inventory = &preparation->inventory;
    if (inventory->count == preparation->inventory_capacity) {
        u32 capacity = preparation->inventory_capacity ? preparation->inventory_capacity * 2 : 256;
        if (preparation->inventory_capacity > 0x7FFFFFFFu / sizeof(u32) / 2) {
            return 0;
        }
        u32 *hashes = static_cast<u32 *>(s->host.heap_alloc(capacity * sizeof(u32)));
        if (!hashes) {
            return 0;
        }
        if (inventory->hashes) {
            cp(hashes, inventory->hashes, inventory->count * sizeof(u32));
            s->host.heap_free(inventory->hashes);
        }
        inventory->hashes = hashes;
        preparation->inventory_capacity = capacity;
    }
    if (bytes > ~0ULL - inventory->bytes) {
        return 0;
    }
    inventory->hashes[inventory->count++] = resource_pack_joaat_hash(path + preparation->prefix_length);
    inventory->bytes += bytes;
    return 1;
}

static int collect_inputs(NativePreparation *preparation, const char *directory) {
    char name[WT_FS_MAX_PATH], path[WT_FS_MAX_PATH];
    if (!wt_fs_copy_text(preparation->directories[0].path, WT_FS_MAX_PATH, directory) ||
        !wt_fs_open_directory(directory, &preparation->directories[0].handle)) {
        return 0;
    }
    preparation->depth = 1;
    while (preparation->depth) {
        NativeDirectory *current = &preparation->directories[preparation->depth - 1];
        if (current->next == current->count) {
            if (!wt_fs_read_directory(&current->handle, current->entries, NATIVE_DIRECTORY_BATCH, &current->count)) {
                return 0;
            }
            current->next = 0;
            if (!current->count) {
                wt_fs_close_directory(&current->handle);
                preparation->depth--;
                continue;
            }
        }
        const WtFsDirectoryEntry *entry = &current->entries[current->next++];
        if (!wt_fs_entry_name_utf8(entry, name, sizeof(name)) || !wt_fs_validate_relative(name) ||
            !wt_fs_join(path, sizeof(path), current->path, name)) {
            return 0;
        }
        if (wt_fs_entry_is_directory(entry)) {
            if (preparation->depth == NATIVE_DEPTH_LIMIT) {
                return 0;
            }
            NativeDirectory *child = &preparation->directories[preparation->depth];
            child->count = child->next = 0;
            if (!wt_fs_copy_text(child->path, sizeof(child->path), path) ||
                !wt_fs_open_directory(path, &child->handle)) {
                return 0;
            }
            preparation->depth++;
            continue;
        }
        long long bytes = wt_fs_entry_size(entry);
        /* CTR-SDK defines directory-entry sizes only for SDMC archives */
        if ((text_len(directory) < 5 || __builtin_memcmp(directory, "sdmc:", 5)) && !wt_fs_file_size(path, &bytes)) {
            return 0;
        }
        if (bytes < 0 || (preparation->collect_inventory && !inventory_add(preparation, path, bytes))) {
            return 0;
        }
        if (streq(path + preparation->prefix_length, ".numc3ds-native.bin")) {
            continue;
        }
        int texture = suffix(name, ".3dst");
        int kind;
        if (texture) {
            kind = 1;
        } else {
            if (suffix(name, ".json")) {
                kind = 0;
            } else {
                kind = 2;
            }
        }
        /* the adapted native manifest is an output when a Bedrock manifest exists */
        if (!texture && streq(path + preparation->prefix_length, "pack_manifest.json")) {
            char source[WT_FS_MAX_PATH];
            if (!wt_fs_join(source, sizeof(source), directory, "manifest.json")) {
                return 0;
            }
            if (wt_fs_file_exists(source)) {
                kind = 2;
            }
        }
        if (++preparation->input_count > NATIVE_FILE_LIMIT || bytes > 0x7FFFFFFF ||
            (kind != 2 && (bytes <= 0 || bytes > NATIVE_INPUT_LIMIT)) ||
            (texture && ++preparation->texture_count > NATIVE_TEXTURE_LIMIT)) {
            return 0;
        }
        NativeInput *input = static_cast<NativeInput *>(s->host.heap_alloc(sizeof(*input) + text_len(path) + 1));
        if (!input) {
            return 0;
        }
        input->bytes = bytes;
        input->texture = kind;
        cp(input->path, path, text_len(path) + 1);
        input->next = preparation->inputs;
        preparation->inputs = input;
    }
    preparation->inputs = sort_inputs(preparation->inputs, preparation->prefix_length);
    return 1;
}

static int input_digest(NativePreparation *preparation, u8 digest[32]) {
    preparation->inventory.files = pack_file_digests_create(preparation->inputs, preparation->prefix_length);
    return preparation->inventory.files &&
           pack_native_input_fingerprint_files(preparation->inputs, preparation->prefix_length,
                                               NATIVE_PREPARE_REVISION, digest, nullptr, nullptr,
                                               preparation->inventory.files);
}

static int prepare_inventory(const char *directory, const char *uuid, const char *version, u8 digest[32], int *changed,
                             PackNativeInventory *inventory) {
    u8 key[32], content[32];
    PackNativeInventory cached = {};
    u32 started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    if (changed) {
        *changed = 0;
    }
    if (inventory) {
        zero(inventory, sizeof(*inventory));
    }
    if (!pack_prepared_cache_key(directory, uuid, version, NATIVE_PREPARE_REVISION, key)) {
        return native_failure("manifest_identity", directory);
    }
    if (pack_prepared_cache_read(directory, key, content, &cached)) {
        if (digest) {
            cp(digest, content, 32);
        }
        DIAGNOSTIC_IF_ENABLED(
            NET_LOG_INFO, diagnostic_pack_native_prepare_native_prepare_cache_hit(
                              cached.count - 1, reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - started));
        if (inventory) {
            *inventory = cached;
        } else {
            s->host.heap_free(cached.hashes);
            pack_file_digests_close(cached.files);
        }
        return 1;
    }
    NativePreparation *preparation = static_cast<NativePreparation *>(s->host.heap_alloc(sizeof(*preparation)));
    char marker_path[WT_FS_MAX_PATH], manifest_path[WT_FS_MAX_PATH];
    int success = 0;
    const char *operation = "allocate";
    if (!preparation) {
        return 0;
    }
    zero(preparation, sizeof(*preparation));
    preparation->prefix_length = text_len(directory);
    if (preparation->prefix_length && directory[preparation->prefix_length - 1] != '/') {
        preparation->prefix_length++;
    }
    operation = "inventory";
    {
        if (!collect_inputs(preparation, directory) ||
            !wt_fs_join(marker_path, sizeof(marker_path), directory, ".numc3ds-native.bin")) {
            goto cleanup;
        }
        if (changed) {
            *changed = 1;
        }
        operation = "manifest";
        if (wt_fs_exists(marker_path, nullptr) && !wt_fs_delete_file(marker_path)) {
            goto cleanup;
        }
        if (!pack_manifest_convert(directory, uuid, version)) {
            goto cleanup;
        }
        operation = "binary_json";
        if (!pack_json_inputs_convert(preparation->inputs)) {
            goto cleanup;
        }
        if (!wt_fs_join(manifest_path, sizeof(manifest_path), directory, "pack_manifest.json") ||
            !pack_binary_json_convert(manifest_path)) {
            goto cleanup;
        }
        operation = "geometry";
        if (!pack_native_geometry_build(directory, preparation->inputs, preparation->prefix_length)) {
            goto cleanup;
        }
        while (preparation->inputs) {
            NativeInput *next = preparation->inputs->next;
            s->host.heap_free(preparation->inputs);
            preparation->inputs = next;
        }
        preparation->input_count = preparation->texture_count = 0;
        preparation->directories[0].count = preparation->directories[0].next = 0;
        preparation->collect_inventory = 1;
        operation = "fingerprint";
        if (!collect_inputs(preparation, directory) || !input_digest(preparation, content)) {
            goto cleanup;
        }
        operation = "publish";
        u32 cache_size = pack_prepared_cache_size(&preparation->inventory);
        if (!cache_size || !inventory_add(preparation, marker_path, cache_size) ||
            !pack_prepared_cache_key(directory, uuid, version, NATIVE_PREPARE_REVISION, key)) {
            goto cleanup;
        }
        resource_pack_sort_hashes(preparation->inventory.hashes, preparation->inventory.count);
        success = pack_prepared_cache_write(directory, key, content, &preparation->inventory);
        if (success) {
            DIAGNOSTIC_IF_ENABLED(
                NET_LOG_INFO,
                diagnostic_pack_native_prepare_native_prepare_ready(
                    preparation->input_count, reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - started));
        }
    }
cleanup:
    if (success && inventory) {
        *inventory = preparation->inventory;
        preparation->inventory.hashes = nullptr;
        preparation->inventory.files = nullptr;
    }
    pack_file_digests_close(preparation->inventory.files);
    if (preparation->inventory.hashes) {
        s->host.heap_free(preparation->inventory.hashes);
    }
    if (success && digest) {
        cp(digest, content, 32);
    }
    while (preparation->depth) {
        wt_fs_close_directory(&preparation->directories[--preparation->depth].handle);
    }
    while (preparation->inputs) {
        NativeInput *input = preparation->inputs;
        preparation->inputs = input->next;
        s->host.heap_free(input);
    }
    s->host.heap_free(preparation);
    return success ? 1 : native_failure(operation, directory);
}

struct PreparationJob {
    const char *directory, *uuid, *version;
    u8 *digest;
    int *changed;
    PackNativeInventory *inventory;
};

static int prepare_job(void *context) {
    PreparationJob *job = static_cast<PreparationJob *>(context);
    return prepare_inventory(job->directory, job->uuid, job->version, job->digest, job->changed, job->inventory) ? 1
                                                                                                                 : -1;
}

int pack_native_prepare_inventory(const char *directory, const char *uuid, const char *version, u8 digest[32],
                                  int *changed, PackNativeInventory *inventory) {
    PreparationJob job = {directory, uuid, version, digest, changed, inventory};
    return pack_work_run(prepare_job, &job) == 1;
}
