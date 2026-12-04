#include "pack_geometry_merge.h"
#include "pack_geometry.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"

enum { MERGE_ENTRY_LIMIT = 16384, MERGE_INPUT_BYTES = 8 * 1024 * 1024, MERGE_WRITE_RECORDS = 128 };

struct GeometryIndex {
    u32 hash;
    u32 first;
    u32 count;
};

struct MergedGeometryEntry {
    GeometryIndex index;
    PackGeometryRectangle *rectangles;
};

struct PackGeometryMerge {
    const PackGeometryLayer *layers;
    u32 layer_count;
    u32 next_layer;
    MergedGeometryEntry *entries;
    u32 entry_count;
    u32 capacity;
    u32 rectangle_count;
    u32 next_entry;
    u32 next_rectangle;
    u32 file_offset;
    WtFsFile file;
    char output[WT_FS_MAX_PATH];
    int created;
    int failed;
    int complete;
};

static int write_bytes(PackGeometryMerge *merge, const void *bytes, u32 length) {
    u32 written;
    if (!wt_fs_write_unflushed(&merge->file, merge->file_offset, bytes, length, &written) || written != length) {
        return 0;
    }
    merge->file_offset += length;
    return 1;
}

static u32 find_entry(const PackGeometryMerge *merge, u32 hash) {
    u32 first = 0;
    u32 last = merge->entry_count;
    while (first < last) {
        u32 middle = first + (last - first) / 2u;
        if (merge->entries[middle].index.hash < hash) {
            first = middle + 1u;
        } else {
            last = middle;
        }
    }
    return first;
}

static int reserve_entry(PackGeometryMerge *merge) {
    if (merge->entry_count < merge->capacity) {
        return 1;
    }
    if (merge->capacity == MERGE_ENTRY_LIMIT) {
        return 0;
    }
    u32 capacity;
    capacity = merge->capacity ? merge->capacity * 2u : 64;
    MergedGeometryEntry *entries;
    entries = static_cast<MergedGeometryEntry *>(s->host.heap_alloc(capacity * sizeof(*entries)));
    if (!entries) {
        return 0;
    }
    if (merge->entries) {
        cp(entries, merge->entries, merge->entry_count * sizeof(*entries));
        s->host.heap_free(merge->entries);
    }
    merge->entries = entries;
    merge->capacity = capacity;
    return 1;
}

static int read_geometry(PackGeometryMerge *merge, const u8 *bytes, u32 length) {
    u32 header[2];
    u32 previous_hash = 0;
    if (!bytes || length < sizeof(header) || length > MERGE_INPUT_BYTES) {
        return 0;
    }
    cp(header, bytes, sizeof(header));
    if (!header[0] || header[0] > MERGE_ENTRY_LIMIT || header[0] > (length - sizeof(header)) / sizeof(GeometryIndex)) {
        return 0;
    }
    u32 rectangle_offset = sizeof(header) + header[0] * sizeof(GeometryIndex);
    if (header[1] > (length - rectangle_offset) / sizeof(PackGeometryRectangle) ||
        length - rectangle_offset != header[1] * sizeof(PackGeometryRectangle)) {
        return 0;
    }
    for (u32 index = 0; index < header[0]; index++) {
        GeometryIndex entry;
        PackGeometryRectangle *rectangles = nullptr;
        cp(&entry, bytes + sizeof(header) + index * sizeof(entry), sizeof(entry));
        if ((index && previous_hash >= entry.hash) || entry.first > header[1] ||
            entry.count > header[1] - entry.first) {
            return 0;
        }
        previous_hash = entry.hash;
        u32 position = find_entry(merge, entry.hash);
        if (position < merge->entry_count && merge->entries[position].index.hash == entry.hash) {
            continue;
        }
        if (!reserve_entry(merge) || entry.count > MERGE_INPUT_BYTES / sizeof(*rectangles) - merge->rectangle_count) {
            return 0;
        }
        if (entry.count) {
            u32 rectangle_bytes = entry.count * sizeof(*rectangles);
            rectangles = static_cast<PackGeometryRectangle *>(s->host.heap_alloc(rectangle_bytes));
            if (!rectangles) {
                return 0;
            }
            cp(rectangles, bytes + rectangle_offset + entry.first * sizeof(*rectangles), rectangle_bytes);
            for (u32 rectangle = 0; rectangle < entry.count; rectangle++) {
                const PackGeometryRectangle *shape = &rectangles[rectangle];
                if (shape->x < 0 || shape->y < 0 || shape->width <= 0 || shape->height <= 0 ||
                    shape->x > 1024 - shape->width || shape->y > 1024 - shape->height || shape->reserved[0] ||
                    shape->reserved[1]) {
                    s->host.heap_free(rectangles);
                    return 0;
                }
            }
        }
        for (u32 move = merge->entry_count; move > position; move--) {
            merge->entries[move] = merge->entries[move - 1u];
        }
        merge->entries[position].index = entry;
        merge->entries[position].rectangles = rectangles;
        merge->rectangle_count += entry.count;
        merge->entry_count++;
    }
    return 1;
}

static int begin_output(PackGeometryMerge *merge) {
    u32 header[2] = {merge->entry_count, merge->rectangle_count};
    u32 length = sizeof(header) + merge->entry_count * sizeof(GeometryIndex) +
                 merge->rectangle_count * sizeof(PackGeometryRectangle);
    GeometryIndex indices[MERGE_WRITE_RECORDS];
    u32 first_rectangle = 0;
    if (!merge->entry_count || !wt_fs_create_file(merge->output, length)) {
        return 0;
    }
    merge->created = 1;
    if (!wt_fs_open_file(merge->output, 1, &merge->file) || !write_bytes(merge, header, sizeof(header))) {
        return 0;
    }
    for (u32 index = 0; index < merge->entry_count;) {
        u32 count = merge->entry_count - index;
        if (count > MERGE_WRITE_RECORDS) {
            count = MERGE_WRITE_RECORDS;
        }
        for (u32 batch = 0; batch < count; batch++) {
            indices[batch] = merge->entries[index + batch].index;
            indices[batch].first = first_rectangle;
            first_rectangle += indices[batch].count;
        }
        if (!write_bytes(merge, indices, count * sizeof(*indices))) {
            return 0;
        }
        index += count;
    }
    return 1;
}

PackGeometryMerge *pack_geometry_merge_begin(const char *output, const PackGeometryLayer *layers, u32 count) {
    if (!output || !layers || !count || count > 64) {
        return nullptr;
    }
    for (u32 index = 0; index < count; index++) {
        if (!layers[index].assets.read || !layers[index].path || !wt_fs_validate_relative(layers[index].path)) {
            return nullptr;
        }
    }
    PackGeometryMerge *merge;
    merge = static_cast<PackGeometryMerge *>(s->host.heap_alloc(sizeof(*merge)));
    if (!merge) {
        return nullptr;
    }
    zero(merge, sizeof(*merge));
    merge->layers = layers;
    merge->layer_count = count;
    if (!wt_fs_copy_text(merge->output, sizeof(merge->output), output)) {
        pack_geometry_merge_close(merge);
        return nullptr;
    }
    return merge;
}

int pack_geometry_merge_step(PackGeometryMerge *merge) {
    if (!merge || merge->failed) {
        return -1;
    }
    if (merge->complete) {
        return 1;
    }
    if (merge->next_layer < merge->layer_count) {
        const PackGeometryLayer *layer = &merge->layers[merge->next_layer++];
        u8 *bytes = nullptr;
        u32 length = 0;
        int result = layer->assets.read(layer->assets.context, layer->path, &bytes, &length);
        int valid = result == 0 || (result == 1 && read_geometry(merge, bytes, length));
        if (bytes) {
            s->host.heap_free(bytes);
        }
        if (!valid) {
            goto failure;
        }
        return 0;
    }
    if (!merge->created) {
        if (!begin_output(merge)) {
            goto failure;
        }
        return 0;
    }
    while (merge->next_entry < merge->entry_count) {
        const MergedGeometryEntry *entry = &merge->entries[merge->next_entry];
        u32 count = entry->index.count - merge->next_rectangle;
        if (!count) {
            merge->next_entry++;
            merge->next_rectangle = 0;
            continue;
        }
        if (count > MERGE_WRITE_RECORDS) {
            count = MERGE_WRITE_RECORDS;
        }
        if (!write_bytes(merge, entry->rectangles + merge->next_rectangle, count * sizeof(*entry->rectangles))) {
            goto failure;
        }
        merge->next_rectangle += count;
        return 0;
    }
    if (!wt_fs_flush(&merge->file)) {
        goto failure;
    }
    wt_fs_close_file(&merge->file);
    merge->complete = 1;
    return 1;
failure:
    merge->failed = 1;
    wt_fs_close_file(&merge->file);
    if (merge->created) {
        wt_fs_delete_file(merge->output);
        merge->created = 0;
    }
    return -1;
}

void pack_geometry_merge_close(PackGeometryMerge *merge) {
    if (merge) {
        wt_fs_close_file(&merge->file);
        if (merge->created && !merge->complete) {
            wt_fs_delete_file(merge->output);
        }
        for (u32 index = 0; index < merge->entry_count; index++) {
            if (merge->entries[index].rectangles) {
                s->host.heap_free(merge->entries[index].rectangles);
            }
        }
        if (merge->entries) {
            s->host.heap_free(merge->entries);
        }
        s->host.heap_free(merge);
    }
}
