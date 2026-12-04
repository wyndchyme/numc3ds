#include "../../../diagnostics/timing.h"
#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_native_geometry.h"
#include "pack_geometry_cache.h"
#include "../resource_pack_discovery.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

struct GeometryInput {
    NativeInput **textures;
    PackGeometryCache *cache;
    u8 *bytes;
    u32 used, cpu_ms;
};

static int load_texture(void *context, u32 index, PackTexture *texture) {
    GeometryInput *reader = static_cast<GeometryInput *>(context);
    const NativeInput *input = reader->textures[index];
    WtFsFile file = {};
    u8 *bytes = static_cast<u8 *>(s->host.heap_alloc(input->bytes));
    if (!bytes) {
        return 0;
    }
    u32 read;
    int valid = wt_fs_open_file(input->path, 0, &file) && wt_fs_read(&file, 0, bytes, input->bytes, &read) &&
                read == input->bytes;
    wt_fs_close_file(&file);
    if (valid) {
        valid = pack_texture_decode_3dst(bytes, input->bytes, texture);
    }
    s->host.heap_free(bytes);
    return valid;
}

static int begin(void *context, const NativeInput *input) {
    GeometryInput *reader = static_cast<GeometryInput *>(context);
    reader->used = 0;
    reader->bytes = static_cast<u8 *>(s->host.heap_alloc(input->bytes));
    return reader->bytes != nullptr;
}
static int data(void *context, const NativeInput *input, const void *bytes, u32 count) {
    GeometryInput *reader = static_cast<GeometryInput *>(context);
    if (count > input->bytes - reader->used) {
        return 0;
    }
    cp(reader->bytes + reader->used, bytes, count);
    reader->used += count;
    return 1;
}
static int end(void *context, const NativeInput *input) {
    GeometryInput *reader = static_cast<GeometryInput *>(context);
    PackTexture texture = {};
    u32 started = diagnostic_clock_milliseconds();
    int valid = reader->used == input->bytes && pack_texture_decode_3dst(reader->bytes, input->bytes, &texture) &&
                pack_geometry_cache_measure_texture(reader->cache, input->texture, &texture);
    pack_texture_release(&texture);
    s->host.heap_free(reader->bytes);
    reader->bytes = nullptr;
    reader->cpu_ms += diagnostic_clock_milliseconds() - started;
    return valid;
}

int pack_native_geometry_build(const char *directory, const NativeInput *inputs, u32 prefix) {
    u32 started = diagnostic_clock_milliseconds();
    char path[WT_FS_MAX_PATH], relative[WT_FS_MAX_PATH];
    u32 count = 0;
    for (const NativeInput *input = inputs; input; input = input->next) {
        if (input->texture == 1) {
            count++;
        }
    }
    if (!wt_fs_join(path, sizeof(path), directory, ".numc3ds-geometry.bin")) {
        return 0;
    }
    if (!count) {
        return !wt_fs_exists(path, nullptr) || wt_fs_delete_file(path);
    }
    u32 *hashes = static_cast<u32 *>(s->host.heap_alloc(count * sizeof(u32)));
    GeometryInput reader = {};
    reader.textures = static_cast<NativeInput **>(s->host.heap_alloc(count * sizeof(*reader.textures)));
    NativeInput *head = nullptr;
    NativeInput **tail = &head;
    int result = 0;
    u32 index = 0;
    {
        if (!hashes || !reader.textures) {
            goto cleanup;
        }
        for (const NativeInput *input = inputs; input; input = input->next) {
            if (input->texture != 1) {
                continue;
            }
            const char *name = input->path + prefix;
            u32 length = text_len(name);
            if (length < 5 || length >= sizeof(relative)) {
                goto cleanup;
            }
            cp(relative, name, length - 5);
            relative[length - 5] = 0;
            hashes[index] = resource_pack_joaat_hash(relative);
            NativeInput *copy =
                static_cast<NativeInput *>(s->host.heap_alloc(sizeof(*copy) + text_len(input->path) + 1));
            if (!copy) {
                goto cleanup;
            }
            copy->next = nullptr;
            copy->texture = index;
            copy->bytes = input->bytes;
            cp(copy->path, input->path, text_len(input->path) + 1);
            reader.textures[index++] = copy;
            *tail = copy;
            tail = &copy->next;
        }
        reader.cache = pack_geometry_cache_begin(path, hashes, count, load_texture, &reader);
        const PackInputVisitor visitor = {
            .begin = begin, .data = data, .end = end, .checksum_flags = {}, .checksums = {}, .resolve = {}};
        if (!reader.cache || !pack_input_read(head, &visitor, &reader)) {
            goto cleanup;
        }
        do {
            result = pack_geometry_cache_step(reader.cache);
        } while (!result);
    }
cleanup:
    if (reader.bytes) {
        s->host.heap_free(reader.bytes);
    }
    if (reader.cache) {
        pack_geometry_cache_close(reader.cache);
    }
    while (head) {
        NativeInput *next = head->next;
        s->host.heap_free(head);
        head = next;
    }
    if (reader.textures) {
        s->host.heap_free(reader.textures);
    }
    if (hashes) {
        s->host.heap_free(hashes);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_native_geometry_native_geometry_timing(
                                            count, reader.cpu_ms, diagnostic_clock_milliseconds() - started));
    return result == 1;
}
