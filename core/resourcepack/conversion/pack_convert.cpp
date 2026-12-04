#include <memory>
#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_convert.h"
#include "pack_conversion_plan.h"
#include "../storage/pack_store.h"
#include "pack_manifest.h"
#include "pack_texture.h"
#include "pack_geometry_cache.h"
#include "pack_binary_json.h"
#include "../pack_work.h"
#include "../download/pack_decrypt.h"
#include "../resource_pack_discovery.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"
#include "../../../diagnostics/pack_conversion_trace.h"

enum { CONVERSION_DEPTH_LIMIT = 16, CONVERSION_INPUT_LIMIT = 8 * 1024 * 1024 };

struct ConversionDirectory {
    WtFsDirectory directory;
    char path[WT_FS_MAX_PATH];
};

struct ConversionTexture {
    ConversionTexture *next;
    u32 bytes;
    PackConversionTrace *trace;
    char path[];
};

struct DecryptionFile {
    DecryptionFile *next;
    char path[];
};

struct PackConversion {
    char directory[WT_FS_MAX_PATH];
    char uuid[64];
    char version[64];
    u8 key[64];
    u32 key_length;
    int decrypting;
    PackDecrypt *decryption;
    DecryptionFile *pending_decryption;
    u32 decryption_file_count;
    ConversionDirectory directories[CONVERSION_DEPTH_LIMIT];
    unsigned depth;
    unsigned texture_count;
    int outputs_started;
    int outputs_finished;
    int trace_reported;
    PackConversionTrace trace;
    ConversionTexture *textures;
    ConversionTexture *next_texture;
    ConversionTexture **tail;
    ConversionTexture **geometry_sources;
    PackGeometryCache *geometry;
};

PackConversion *pack_convert_begin(const char *directory, const char *uuid, const char *version, const u8 *key,
                                   u32 key_length) {
    if (!uuid || !version || key_length > 64 || (key_length && !key)) {
        return nullptr;
    }
    PackConversion *conversion;
    conversion = static_cast<PackConversion *>(s->host.heap_alloc(sizeof(*conversion)));
    if (!conversion) {
        return nullptr;
    }
    std::construct_at(conversion);
    conversion->tail = &conversion->textures;
    conversion->decrypting = key_length != 0;
    if (key_length) {
        cp(conversion->key, key, key_length);
    }
    conversion->key_length = key_length;
    if (!wt_fs_copy_text(conversion->directory, sizeof(conversion->directory), directory) ||
        !wt_fs_copy_text(conversion->uuid, sizeof(conversion->uuid), uuid) ||
        !wt_fs_copy_text(conversion->version, sizeof(conversion->version), version) ||
        !wt_fs_copy_text(conversion->directories[0].path, WT_FS_MAX_PATH, directory) ||
        (!conversion->decrypting && !pack_manifest_convert(directory, uuid, version)) ||
        !wt_fs_open_directory(directory, &conversion->directories[0].directory)) {
        pack_convert_close(conversion);
        return nullptr;
    }
    conversion->depth = 1;
    return conversion;
}

static int texture_failure(const char *path, const char *operation, u32 width, u32 height) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_convert_texture_failed(operation, width, height, path));
    return 0;
}

static int convert_texture(const char *path, long long length, PackConversionTrace *trace) {
    WtFsFile file;
    PackTexture texture;
    char output[WT_FS_MAX_PATH];
    u32 name_length = text_len(path);
    if (name_length < 4 || name_length + 1 >= sizeof(output) || length <= 0 || length > CONVERSION_INPUT_LIMIT) {
        return 0;
    }
    u32 started = diagnostic_clock_milliseconds();
    u8 *bytes = static_cast<u8 *>(s->host.heap_alloc(static_cast<u32>(length)));
    if (!bytes) {
        return 0;
    }
    if (!wt_fs_open_file(path, 0, &file)) {
        s->host.heap_free(bytes);
        return texture_failure(path, "open", 0, 0);
    }
    u32 read;
    int success = wt_fs_read(&file, 0, bytes, length, &read) && read == length;
    wt_fs_close_file(&file);
    if (!success) {
        s->host.heap_free(bytes);
        return texture_failure(path, "read", 0, 0);
    }
    pack_conversion_trace_end(trace, PACK_CONVERT_READ, started);
    started = diagnostic_clock_milliseconds();
    success = pack_texture_decode_image(bytes, length, &texture);
    pack_conversion_trace_end(trace, PACK_CONVERT_DECODE, started);
    s->host.heap_free(bytes);
    if (!success) {
        return texture_failure(path, "decode", 0, 0);
    }
    cp(output, path, name_length - 4);
    cp(output + name_length - 4, ".3dst", 6);
    started = diagnostic_clock_milliseconds();
    if (wt_fs_exists(output, nullptr)) {
        success = wt_fs_delete_file(output);
    }
    if (success) {
        success = pack_texture_write_3dst(output, &texture);
    }
    pack_conversion_trace_end(trace, PACK_CONVERT_WRITE, started);
    if (!success) {
        texture_failure(path, "write", texture.width, texture.height);
    }
    pack_texture_release(&texture);
    return success;
}

static int convert_texture_job(void *context) {
    ConversionTexture *texture = static_cast<ConversionTexture *>(context);
    return convert_texture(texture->path, texture->bytes, texture->trace) ? 1 : -1;
}

static int load_geometry_texture(void *context, u32 source_index, PackTexture *texture) {
    PackConversion *conversion = static_cast<PackConversion *>(context);
    const char *source = conversion->geometry_sources[source_index]->path;
    char path[WT_FS_MAX_PATH];
    u32 length = text_len(source);
    WtFsFile file;
    if (length < 4 || length + 1 >= sizeof(path)) {
        return 0;
    }
    cp(path, source, length - 4);
    cp(path + length - 4, ".3dst", 6);
    long long size;
    if (!wt_fs_file_size(path, &size) || size <= 0 || size > CONVERSION_INPUT_LIMIT) {
        return 0;
    }
    u8 *bytes = static_cast<u8 *>(s->host.heap_alloc(static_cast<u32>(size)));
    if (!bytes) {
        return 0;
    }
    if (!wt_fs_open_file(path, 0, &file)) {
        s->host.heap_free(bytes);
        return 0;
    }
    u32 read;
    int success = wt_fs_read(&file, 0, bytes, size, &read) && read == size;
    wt_fs_close_file(&file);
    if (success) {
        success = pack_texture_decode_3dst(bytes, size, texture);
    }
    s->host.heap_free(bytes);
    return success;
}

static int prepare_geometry(PackConversion *conversion) {
    u32 index = 0;
    u32 prefix_length = text_len(conversion->directory);
    char path[WT_FS_MAX_PATH];
    char relative[WT_FS_MAX_PATH];
    ConversionTexture *texture = conversion->textures;
    conversion->geometry_sources =
        static_cast<ConversionTexture **>(s->host.heap_alloc(conversion->texture_count * sizeof(ConversionTexture *)));
    u32 *hashes = static_cast<u32 *>(s->host.heap_alloc(conversion->texture_count * sizeof(u32)));
    if (!conversion->geometry_sources || !hashes) {
        if (hashes) {
            s->host.heap_free(hashes);
        }
        return 0;
    }
    while (texture) {
        const char *name = texture->path + prefix_length;
        if (*name == '/') {
            name++;
        }
        u32 length = text_len(name);
        cp(relative, name, length - 4);
        relative[length - 4] = 0;
        hashes[index] = resource_pack_joaat_hash(relative);
        conversion->geometry_sources[index] = texture;
        index++;
        texture = texture->next;
    }
    if (wt_fs_join(path, sizeof(path), conversion->directory, ".numc3ds-geometry.bin")) {
        conversion->geometry =
            pack_geometry_cache_begin(path, hashes, conversion->texture_count, load_geometry_texture, conversion);
    }
    s->host.heap_free(hashes);
    return conversion->geometry != nullptr;
}

static int conversion_failure(const char *operation, const char *path) {
    const char *filename = path;
    for (const char *character = path; *character; character++) {
        if (*character == '/') {
            filename = character + 1;
        }
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_convert_conversion_failed(operation, filename, path));
    return -1;
}

static int prepare_outputs(PackConversion *conversion) {
    if (!pack_store_applies(conversion->directory) || !pack_store_available(conversion->directory)) {
        return 1;
    }
    u32 bytes = 0;
    for (ConversionTexture *texture = conversion->textures; texture; texture = texture->next) {
        u32 output;
        if (!pack_conversion_output_size(texture->path, &output)) {
            return conversion_failure("texture_header", texture->path);
        }
        if (output > 0x7FFFFFFFu - bytes) {
            return conversion_failure("texture_output_size", texture->path);
        }
        bytes += output;
    }
    if (!pack_store_outputs_begin(conversion->directory, bytes)) {
        return conversion_failure("texture_storage", conversion->directory);
    }
    conversion->outputs_started = 1;
    return 1;
}

int pack_convert_step(PackConversion *conversion) {
    WtFsDirectoryEntry entry;
    char name[WT_FS_MAX_PATH];
    char path[WT_FS_MAX_PATH];
    if (!conversion) {
        return -1;
    }
    if (conversion->decryption) {
        int result = pack_decrypt_step(conversion->decryption);
        if (result <= 0) {
            if (result < 0) {
                return conversion_failure("decrypt", conversion->pending_decryption->path);
            }
            return result;
        }
        result = pack_decrypt_replace_source(conversion->decryption);
        pack_decrypt_close(conversion->decryption);
        conversion->decryption = nullptr;
        if (result) {
            DecryptionFile *file = conversion->pending_decryption;
            conversion->pending_decryption = file->next;
            s->host.heap_free(file);
        }
        return result ? 0 : conversion_failure("replace_decrypted_file", conversion->pending_decryption->path);
    }
    if (!conversion->depth) {
        if (conversion->decrypting) {
            if (conversion->pending_decryption) {
                conversion->decryption =
                    pack_decrypt_begin(conversion->pending_decryption->path, conversion->key, conversion->key_length);
                return conversion->decryption
                           ? 0
                           : conversion_failure("open_decryption", conversion->pending_decryption->path);
            }
            if (!pack_manifest_convert(conversion->directory, conversion->uuid, conversion->version) ||
                !wt_fs_open_directory(conversion->directory, &conversion->directories[0].directory)) {
                return conversion_failure("manifest", conversion->directory);
            }
            conversion->decrypting = 0;
            conversion->depth = 1;
            return 0;
        }
        ConversionTexture *texture = conversion->next_texture;
        int success;
        if (!texture) {
            if (!conversion->texture_count) {
                return 1;
            }
            if (conversion->outputs_started && !conversion->outputs_finished) {
                u32 started = diagnostic_clock_milliseconds();
                if (!pack_store_outputs_finish(conversion->directory)) {
                    return conversion_failure("texture_flush", conversion->directory);
                }
                pack_conversion_trace_end(&conversion->trace, PACK_CONVERT_WRITE, started);
                conversion->outputs_finished = 1;
            }
            if (!conversion->trace_reported) {
                pack_conversion_trace_report(&conversion->trace);
                conversion->trace_reported = 1;
            }
            if (!conversion->geometry) {
                return prepare_geometry(conversion) ? 0 : conversion_failure("prepare_geometry", conversion->directory);
            }
            success = pack_geometry_cache_step(conversion->geometry);
            return success < 0 ? conversion_failure("geometry", conversion->directory) : success;
        }
        if (texture == conversion->textures) {
            int prepared = prepare_outputs(conversion);
            if (prepared < 0) {
                return prepared;
            }
        }
        ConversionTexture *second = texture->next;
        success = pack_work_pair(convert_texture_job, texture, second) == 1;
        conversion->next_texture = second ? second->next : texture->next;
        return success ? 0 : conversion_failure("texture", texture->path);
    }
    ConversionDirectory *current = &conversion->directories[conversion->depth - 1];
    int count;
    if (!wt_fs_read_directory(&current->directory, &entry, 1, &count)) {
        return -1;
    }
    if (!count) {
        wt_fs_close_directory(&current->directory);
        current->directory.handle = nullptr;
        conversion->depth--;
        if (!conversion->depth) {
            conversion->next_texture = conversion->textures;
        }
        return 0;
    }
    if (!wt_fs_entry_name_utf8(&entry, name, sizeof(name)) || !wt_fs_validate_relative(name) ||
        !wt_fs_join(path, sizeof(path), current->path, name)) {
        return -1;
    }
    if (wt_fs_entry_is_directory(&entry)) {
        if (conversion->depth == CONVERSION_DEPTH_LIMIT) {
            return -1;
        }
        ConversionDirectory *child = &conversion->directories[conversion->depth];
        if (!wt_fs_copy_text(child->path, sizeof(child->path), path) ||
            !wt_fs_open_directory(path, &child->directory)) {
            return -1;
        }
        conversion->depth++;
        return 0;
    }
    if (conversion->decrypting) {
        u32 path_length = text_len(path);
        if (conversion->decryption_file_count == 16384) {
            return -1;
        }
        DecryptionFile *file;
        file = static_cast<DecryptionFile *>(s->host.heap_alloc(sizeof(*file) + path_length + 1));
        if (!file) {
            return -1;
        }
        cp(file->path, path, path_length + 1);
        file->next = conversion->pending_decryption;
        conversion->pending_decryption = file;
        conversion->decryption_file_count++;
        return 0;
    }
    u32 length = text_len(name);
    if (length >= 5 && streq(name + length - 5, ".json")) {
        return pack_binary_json_convert(path) ? 0 : conversion_failure("binary_json", path);
    }
    int is_png = length >= 4 && name[length - 4] == '.' && (name[length - 3] | 32) == 'p' &&
                 (name[length - 2] | 32) == 'n' && (name[length - 1] | 32) == 'g';
    int is_tga = length >= 4 && name[length - 4] == '.' && (name[length - 3] | 32) == 't' &&
                 (name[length - 2] | 32) == 'g' && (name[length - 1] | 32) == 'a';
    if (is_png || is_tga) {
        long long bytes = wt_fs_entry_size(&entry);
        u32 path_length = text_len(path);
        if (is_tga) {
            char png_path[WT_FS_MAX_PATH];
            cp(png_path, path, path_length - 4);
            cp(png_path + path_length - 4, ".png", 5);
            if (wt_fs_exists(png_path, nullptr)) {
                return 0;
            }
        }
        if (++conversion->texture_count > 4096 || bytes <= 0 || bytes > CONVERSION_INPUT_LIMIT) {
            return -1;
        }
        ConversionTexture *texture;
        texture = static_cast<ConversionTexture *>(s->host.heap_alloc(sizeof(*texture) + path_length + 1));
        if (!texture) {
            return -1;
        }
        texture->next = nullptr;
        texture->bytes = bytes;
        texture->trace = &conversion->trace;
        cp(texture->path, path, path_length + 1);
        *conversion->tail = texture;
        conversion->tail = &texture->next;
    }
    return 0;
}

void pack_convert_close(PackConversion *conversion) {
    if (conversion) {
        if (conversion->outputs_started && !conversion->outputs_finished) {
            pack_store_outputs_abort(conversion->directory);
        }
        pack_geometry_cache_close(conversion->geometry);
        pack_decrypt_close(conversion->decryption);
        while (conversion->pending_decryption) {
            DecryptionFile *file = conversion->pending_decryption;
            conversion->pending_decryption = file->next;
            s->host.heap_free(file);
        }
        if (conversion->geometry_sources) {
            s->host.heap_free(conversion->geometry_sources);
        }
        for (unsigned index = 0; index < conversion->depth; index++) {
            if (conversion->directories[index].directory.handle) {
                wt_fs_close_directory(&conversion->directories[index].directory);
            }
        }
        while (conversion->textures) {
            ConversionTexture *texture = conversion->textures;
            conversion->textures = texture->next;
            s->host.heap_free(texture);
        }
        zero(conversion->key, sizeof(conversion->key));
        std::destroy_at(conversion);
        s->host.heap_free(conversion);
    }
}
