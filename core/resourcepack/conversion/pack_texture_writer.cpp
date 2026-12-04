#include "../../util/texture_3dst_format.h"
#include "pack_texture.h"
#include "../../state.h"
#include "../storage/pack_store.h"
#include "../../world_transfer/world_transfer_fs.h"

enum { TEXTURE_WRITE_BUFFER_BYTES = 65536 };

struct PackTextureWriter {
    WtFsFile file;
    PackStoreOutput *packed;
    char path[WT_FS_MAX_PATH];
    u8 *buffer;
    u32 buffer_capacity;
    u32 buffer_used;
    u32 storage_width;
    u32 storage_height;
    u32 width;
    u32 height;
    u32 mip_count;
    u32 levels_written;
    u32 offset;
    int created;
    int failed;
    int complete;
};

u32 pack_texture_storage_dimension(u32 logical) {
    u32 storage = 8;
    while (storage < logical) {
        storage *= 2u;
    }
    return storage;
}

static const u8 morton_x[8] = {0, 1, 4, 5, 16, 17, 20, 21};
static const u8 morton_y[8] = {0, 2, 8, 10, 32, 34, 40, 42};

PackTextureWriter *pack_texture_writer_begin(const char *path, u32 width, u32 height, u32 mip_count) {
    Texture3dstHeader header;
    u32 file_bytes = sizeof(header);
    if (!path || !width || !height || width > PACK_TEXTURE_DIMENSION_LIMIT || height > PACK_TEXTURE_DIMENSION_LIMIT ||
        !mip_count || mip_count > 8) {
        return nullptr;
    }
    header.magic = TEXTURE_3DST_MAGIC;
    header.version = TEXTURE_3DST_VERSION;
    header.format = TEXTURE_3DST_RGBA8;
    header.storage_width = pack_texture_storage_dimension(width);
    header.storage_height = pack_texture_storage_dimension(height);
    header.width = width;
    header.height = height;
    header.mip_count = mip_count;
    if ((header.storage_width >> (mip_count - 1u)) < 8 || (header.storage_height >> (mip_count - 1u)) < 8 ||
        !(width >> (mip_count - 1u)) || !(height >> (mip_count - 1u))) {
        return nullptr;
    }
    PackTextureWriter *writer;
    writer = static_cast<PackTextureWriter *>(s->host.heap_alloc(sizeof(*writer)));
    if (!writer) {
        return nullptr;
    }
    zero(writer, sizeof(*writer));
    {
        if (!wt_fs_copy_text(writer->path, sizeof(writer->path), path)) {
            goto failure;
        }
        for (u32 level = 0; level < mip_count; level++) {
            file_bytes += (header.storage_width >> level) * (header.storage_height >> level) * 4u;
        }
        writer->buffer_capacity = file_bytes;
        if (writer->buffer_capacity > TEXTURE_WRITE_BUFFER_BYTES) {
            writer->buffer_capacity = TEXTURE_WRITE_BUFFER_BYTES;
        }
        writer->buffer = static_cast<u8 *>(s->host.heap_alloc(writer->buffer_capacity));
        if (!writer->buffer) {
            goto failure;
        }
        int packed = pack_store_output_open(path, file_bytes, &writer->packed);
        if (!packed) {
            goto failure;
        }
        if (packed < 0) {
            if (!wt_fs_create_file(path, file_bytes)) {
                goto failure;
            }
            writer->created = 1;
            if (!wt_fs_open_file(path, 1, &writer->file)) {
                goto failure;
            }
        }
        cp(writer->buffer, &header, sizeof(header));
        writer->buffer_used = sizeof(header);
        writer->storage_width = header.storage_width;
        writer->storage_height = header.storage_height;
        writer->width = width;
        writer->height = height;
        writer->mip_count = mip_count;
        writer->offset = 0;
        return writer;
    }
failure:
    pack_texture_writer_close(writer);
    return nullptr;
}

static int flush_pixels(PackTextureWriter *writer) {
    u32 written;
    int ok =
        writer->packed
            ? pack_store_output_write(writer->packed, writer->offset, writer->buffer, writer->buffer_used)
            : (wt_fs_write_unflushed(&writer->file, writer->offset, writer->buffer, writer->buffer_used, &written) &&
               written == writer->buffer_used);
    if (!ok) {
        writer->failed = 1;
        return 0;
    }
    writer->offset += writer->buffer_used;
    writer->buffer_used = 0;
    return 1;
}

int pack_texture_writer_level(PackTextureWriter *writer, const PackTexture *texture) {
    if (!writer || writer->failed || writer->complete) {
        return 0;
    }
    if (!texture || !texture->pixels || writer->levels_written >= writer->mip_count ||
        texture->width != (writer->width >> writer->levels_written) ||
        texture->height != (writer->height >> writer->levels_written)) {
        writer->failed = 1;
        return 0;
    }
    u32 storage_width;
    storage_width = writer->storage_width >> writer->levels_written;
    u32 storage_height;
    storage_height = writer->storage_height >> writer->levels_written;
    u32 row_bytes = storage_width * 8u * 4u;
    for (u32 gpu_y = 0; gpu_y < storage_height; gpu_y += 8u) {
        if (row_bytes > writer->buffer_capacity - writer->buffer_used) {
            if (!flush_pixels(writer)) {
                return 0;
            }
        }
        for (u32 dy = 0; dy < 8; dy++) {
            u32 logical_y = storage_height - gpu_y - dy - 1u;
            u32 source_y = logical_y < texture->height ? logical_y : texture->height - 1u;
            const u32 *row = reinterpret_cast<const u32 *>(texture->pixels + source_y * texture->width * 4u);
            u32 *output = reinterpret_cast<u32 *>(writer->buffer + writer->buffer_used) + morton_y[dy];
            for (u32 tile = 0; tile < storage_width; tile += 8, output += 64) {
                if (tile + 8 <= texture->width) {
                    const u32 *source = row + tile;
                    output[0] = __builtin_bswap32(source[0]);
                    output[1] = __builtin_bswap32(source[1]);
                    output[4] = __builtin_bswap32(source[2]);
                    output[5] = __builtin_bswap32(source[3]);
                    output[16] = __builtin_bswap32(source[4]);
                    output[17] = __builtin_bswap32(source[5]);
                    output[20] = __builtin_bswap32(source[6]);
                    output[21] = __builtin_bswap32(source[7]);
                } else {
                    for (u32 x = 0; x < 8; x++) {
                        u32 source_x = tile + x < texture->width ? tile + x : texture->width - 1u;
                        output[morton_x[x]] = __builtin_bswap32(row[source_x]);
                    }
                }
            }
        }
        writer->buffer_used += row_bytes;
    }
    writer->levels_written++;
    return 1;
}

int pack_texture_writer_finish(PackTextureWriter *writer) {
    if (!writer || writer->failed || writer->levels_written != writer->mip_count) {
        return 0;
    }
    if (!writer->complete) {
        if (!flush_pixels(writer) ||
            !(writer->packed ? pack_store_output_finish(writer->packed) : wt_fs_flush(&writer->file))) {
            writer->failed = 1;
            return 0;
        }
        wt_fs_close_file(&writer->file);
        writer->complete = 1;
    }
    return 1;
}

void pack_texture_writer_close(PackTextureWriter *writer) {
    if (!writer) {
        return;
    }
    if (writer->file.handle) {
        wt_fs_close_file(&writer->file);
    }
    pack_store_output_close(writer->packed);
    if (writer->created && !writer->complete) {
        wt_fs_delete_file(writer->path);
    }
    if (writer->buffer) {
        s->host.heap_free(writer->buffer);
    }
    s->host.heap_free(writer);
}
