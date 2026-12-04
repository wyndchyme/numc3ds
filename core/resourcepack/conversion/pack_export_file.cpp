#include "pack_export_file.h"
#include "pack_png_export.h"
#include "pack_manifest_export.h"
#include "pack_hud_export.h"
#include "pack_block_export.h"
#include "pack_binary_json.h"
#include "pack_input_file.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"

static int ends_with(const char *text, const char *suffix) {
    unsigned length = text_len(text), ending = text_len(suffix);
    return length >= ending && str_case_eq(text + length - ending, suffix);
}

static int alternate(const PackExportInventory *inventory, const char *name, u32 removed, const char *ending) {
    char relative[WT_FS_MAX_PATH];
    unsigned length = text_len(name);
    if (length < removed || !copy_text_checked(relative, sizeof(relative), name)) {
        return 0;
    }
    relative[length - removed] = 0;
    return append_text_checked(relative, sizeof(relative), ending) && inventory->contains(inventory->context, relative);
}

static int atlas_name(char *name, u32 capacity, const PackExportInventory *inventory) {
    const char *destination = nullptr, *binary = nullptr;
    if (streq(name, "terrain_texture.json")) {
        destination = "textures/terrain_texture.json";
        binary = "textures/terrain_texture.bjson";
    } else if (streq(name, "item_texture.json")) {
        destination = "textures/item_texture.json";
        binary = "textures/item_texture.bjson";
    }
    if (!destination) {
        return 1;
    }
    if (inventory->contains(inventory->context, destination) || inventory->contains(inventory->context, binary)) {
        return 0;
    }
    return copy_text_checked(name, capacity, destination) ? 1 : -1;
}

int pack_export_file(const char *root, const char *relative, char *name, char *source, u32 capacity,
                     PackExportKind *kind, const PackExportInventory *inventory) {
    *kind = PACK_EXPORT_FILE;
    if (!wt_fs_validate_relative(relative) || !copy_text_checked(name, capacity, relative) ||
        !wt_fs_join(source, capacity, root, relative)) {
        return -1;
    }
    if (streq(relative, "resindex.idx") || streq(relative, ".numc3ds-native.bin")) {
        return 0;
    }
    int manifest = streq(relative, "manifest.json") || streq(relative, "pack_manifest.json") ||
                   streq(relative, "pack_manifest.bjson");
    if (manifest) {
        if (!streq(relative, "manifest.json") && inventory->contains(inventory->context, "manifest.json")) {
            return 0;
        }
        if (streq(relative, "pack_manifest.bjson")) {
            if (inventory->contains(inventory->context, "pack_manifest.json")) {
                return 0;
            }
        }
        *kind = PACK_EXPORT_MANIFEST;
        return copy_text_checked(name, capacity, "manifest.json") ? 1 : -1;
    }
    int texture = ends_with(relative, ".3dst");
    int binary = ends_with(relative, ".bjson");
    if (streq(relative, "ui/hud_screen.json")) {
        *kind = PACK_EXPORT_HUD;
    }
    if (!inventory->rotate_textures && streq(relative, "blocks.json")) {
        *kind = PACK_EXPORT_BLOCKS;
    }
    if (!texture && !binary) {
        return atlas_name(name, capacity, inventory);
    }
    if ((texture && (alternate(inventory, relative, 5, ".png") || alternate(inventory, relative, 5, ".tga"))) ||
        (binary && alternate(inventory, relative, 6, ".json"))) {
        return 0;
    }
    name[text_len(name) - (texture ? 5 : 6)] = 0;
    *kind = texture ? PACK_EXPORT_PNG : PACK_EXPORT_JSON;
    if (streq(relative, "ui/hud_screen.bjson")) {
        *kind = PACK_EXPORT_HUD_BINARY;
    }
    if (!inventory->rotate_textures && streq(relative, "blocks.bjson")) {
        *kind = PACK_EXPORT_BLOCKS_BINARY;
    }
    return append_text_checked(name, capacity, texture ? ".png" : ".json") ? atlas_name(name, capacity, inventory) : -1;
}

static int stream_file(const char *source, const PackExportStream *stream, u32 *size) {
    enum { READ_BYTES = 32768 };
    PackInputFile input = {};
    if (!pack_input_file_open(source, &input)) {
        return 0;
    }
    int success = pack_input_file_size(&input, size);
    u8 *bytes = static_cast<u8 *>(success && stream ? s->host.heap_alloc(READ_BYTES) : nullptr);
    if (stream && !bytes) {
        success = 0;
    }
    for (u32 offset = 0; success && stream && offset < *size;) {
        u32 count = *size - offset, read;
        if (count > READ_BYTES) {
            count = READ_BYTES;
        }
        success = pack_input_file_read(&input, offset, bytes, count, &read) && read == count &&
                  stream->write(stream->context, bytes, count);
        offset += count;
    }
    if (bytes) {
        s->host.heap_free(bytes);
    }
    pack_input_file_close(&input);
    return success;
}

int pack_export_write(const char *root, const char *source, PackExportKind kind, const PackExportStream *stream,
                      u32 *size) {
    *size = 0;
    if (kind == PACK_EXPORT_FILE) {
        return stream_file(source, stream, size);
    }
    if (kind == PACK_EXPORT_PNG) {
        return pack_png_export(source, stream, size);
    }
    if (kind == PACK_EXPORT_MANIFEST) {
        return pack_manifest_export(root, stream, size);
    }
    if (kind == PACK_EXPORT_HUD || kind == PACK_EXPORT_HUD_BINARY) {
        return pack_hud_export(root, source, kind == PACK_EXPORT_HUD_BINARY, stream, size);
    }
    if (kind == PACK_EXPORT_BLOCKS || kind == PACK_EXPORT_BLOCKS_BINARY) {
        return pack_block_export(source, kind == PACK_EXPORT_BLOCKS_BINARY, stream, size);
    }
    if (kind != PACK_EXPORT_JSON) {
        return 0;
    }
    NativeJsonValue value;
    if (!pack_binary_json_read(source, &value)) {
        return 0;
    }
    int success = pack_json_export(&value, stream, size);
    pack_json_release(&value);
    return success;
}
