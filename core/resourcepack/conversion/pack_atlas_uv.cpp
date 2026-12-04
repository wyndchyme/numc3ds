#include "pack_atlas.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"

struct AtlasDiskCoordinate {
    float u0;
    float v0;
    float u1;
    float v1;
    u16 width;
    u16 height;
    u32 name_offset;
    u8 page;
    u8 reserved[3];
};

enum { UV_WRITE_BUFFER_BYTES = 32768 };
struct AtlasUvWriter {
    WtFsFile file;
    u8 *bytes;
    u32 used;
    u32 offset;
};

static int flush_bytes(AtlasUvWriter *writer) {
    if (!writer->used) {
        return 1;
    }
    u32 written;
    if (!wt_fs_write_unflushed(&writer->file, writer->offset, writer->bytes, writer->used, &written) ||
        written != writer->used) {
        return 0;
    }
    writer->offset += writer->used;
    writer->used = 0;
    return 1;
}

static int write_bytes(AtlasUvWriter *writer, const void *bytes, u32 length) {
    const u8 *source = static_cast<const u8 *>(bytes);
    while (length) {
        u32 count = UV_WRITE_BUFFER_BYTES - writer->used;
        if (count > length) {
            count = length;
        }
        cp(writer->bytes + writer->used, source, count);
        writer->used += count;
        source += count;
        length -= count;
        if (writer->used == UV_WRITE_BUFFER_BYTES && !flush_bytes(writer)) {
            return 0;
        }
    }
    return 1;
}

int pack_atlas_write_uvs(const char *path, const PackAtlasLayout *layout, const PackAtlasSet *sets, u32 set_count,
                         const PackAtlasCoordinate *coordinates, u32 coordinate_count) {
    AtlasUvWriter writer = {};
    u32 header[3];
    u32 string_bytes = 0;
    u32 name_offset = 0;
    int success = 0;
    if (!path || !layout || !layout->placements || !layout->width || !layout->height ||
        layout->width > PACK_ATLAS_LOGICAL_DIMENSION_LIMIT || layout->height > PACK_ATLAS_LOGICAL_DIMENSION_LIMIT ||
        layout->mip_skip > 5 || !sets || !set_count || set_count > PACK_ATLAS_TILE_LIMIT || !coordinates ||
        !coordinate_count || coordinate_count > PACK_ATLAS_TILE_LIMIT) {
        return 0;
    }
    for (u32 i = 0; i < coordinate_count; i++) {
        const PackAtlasCoordinate *coordinate = &coordinates[i];
        if (!coordinate->name || coordinate->tile_index >= layout->tile_count || coordinate->page != 0) {
            return 0;
        }
        const PackAtlasPlacement *placement = &layout->placements[coordinate->tile_index];
        if (!placement->width || !placement->height || placement->x > layout->width ||
            placement->width > layout->width - placement->x || placement->y > layout->height ||
            placement->height > layout->height - placement->y) {
            return 0;
        }
        u32 length = text_len(coordinate->name);
        if (!length || length >= WT_FS_MAX_PATH) {
            return 0;
        }
        string_bytes += length + 1u;
    }
    PackAtlasSet *sorted_sets;
    sorted_sets = static_cast<PackAtlasSet *>(s->host.heap_alloc(set_count * sizeof(*sorted_sets)));
    if (!sorted_sets) {
        return 0;
    }
    for (u32 i = 0; i < set_count; i++) {
        PackAtlasSet entry = sets[i];
        u32 position = i;
        if (!entry.coordinate_count || entry.first_coordinate >= coordinate_count ||
            entry.coordinate_count > coordinate_count - entry.first_coordinate) {
            goto cleanup;
        }
        while (position && sorted_sets[position - 1].hash > entry.hash) {
            sorted_sets[position] = sorted_sets[position - 1];
            position--;
        }
        if ((position && sorted_sets[position - 1].hash == entry.hash) ||
            (position < i && sorted_sets[position].hash == entry.hash)) {
            goto cleanup;
        }
        sorted_sets[position] = entry;
    }
    header[0] = set_count;
    header[1] = coordinate_count;
    header[2] = string_bytes;
    u32 file_bytes;
    file_bytes = sizeof(header) + string_bytes + coordinate_count * sizeof(AtlasDiskCoordinate) +
                 set_count * sizeof(*sorted_sets);
    writer.bytes = static_cast<u8 *>(s->host.heap_alloc(UV_WRITE_BUFFER_BYTES));
    if (!writer.bytes) {
        goto cleanup;
    }
    if (!wt_fs_create_file(path, file_bytes)) {
        goto cleanup;
    }
    if (!wt_fs_open_file(path, 1, &writer.file)) {
        goto remove_file;
    }
    if (!write_bytes(&writer, header, sizeof(header))) {
        goto close;
    }
    for (u32 i = 0; i < coordinate_count; i++) {
        if (!write_bytes(&writer, coordinates[i].name, text_len(coordinates[i].name) + 1u)) {
            goto close;
        }
    }
    for (u32 i = 0; i < coordinate_count; i++) {
        const PackAtlasCoordinate *coordinate = &coordinates[i];
        const PackAtlasPlacement *placement = &layout->placements[coordinate->tile_index];
        AtlasDiskCoordinate disk;
        zero(&disk, sizeof(disk));
        disk.u0 = static_cast<float>(placement->x) / layout->width;
        disk.v0 = static_cast<float>(placement->y) / layout->height;
        disk.u1 = static_cast<float>(placement->x + placement->width) / layout->width;
        disk.v1 = static_cast<float>(placement->y + placement->height) / layout->height;
        disk.width = layout->width >> layout->mip_skip;
        disk.height = layout->height >> layout->mip_skip;
        disk.name_offset = name_offset;
        disk.page = coordinate->page;
        if (!write_bytes(&writer, &disk, sizeof(disk))) {
            goto close;
        }
        name_offset += text_len(coordinate->name) + 1u;
    }
    success = write_bytes(&writer, sorted_sets, set_count * sizeof(*sorted_sets)) && flush_bytes(&writer) &&
              writer.offset == file_bytes && wt_fs_flush(&writer.file);
close:
    wt_fs_close_file(&writer.file);
remove_file:
    if (!success) {
        wt_fs_delete_file(path);
    }
cleanup:
    if (writer.bytes) {
        s->host.heap_free(writer.bytes);
    }
    s->host.heap_free(sorted_sets);
    return success;
}
