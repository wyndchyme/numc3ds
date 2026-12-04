#include "pack_hud_export.h"
#include "pack_json.h"
#include "pack_binary_json.h"
#include "pack_input_file.h"
#include "pack_texture.h"
#include "../../util/native_json.h"
#include "../../util/texture_3dst_format.h"
#include "../../world_transfer/world_transfer_fs.h"

static int dimensions(void *control, const Texture3dstHeader *header) {
    NativeJsonValue array = {};
    if (!pack_json_parse(reinterpret_cast<const u8 *>("[]"), 2, &array)) {
        return 0;
    }
    const u32 extent[] = {header->width, header->height};
    for (u32 axis = 0; axis < 2; axis++) {
        NativeJsonValue number = {};
        native_json_value_construct_int(&number, extent[axis]);
        native_json_value_append(&array, &number);
        pack_json_release(&number);
    }
    int ok = pack_json_copy_member(control, "uv_size", &array);
    pack_json_release(&array);
    return ok;
}

static int progress_bar(const char *root, void *hud, const char *name, const char *texture) {
    char relative[WT_FS_MAX_PATH], path[WT_FS_MAX_PATH];
    if (!copy_text_checked(relative, sizeof(relative), texture) ||
        !append_text_checked(relative, sizeof(relative), ".3dst") || !wt_fs_join(path, sizeof(path), root, relative)) {
        return 0;
    }
    PackInputFile input = {};
    if (!pack_input_file_open(path, &input)) {
        return 1;
    }
    u8 bytes[sizeof(Texture3dstHeader)];
    u32 read;
    int ok = pack_input_file_read(&input, 0, bytes, sizeof(bytes), &read) && read == sizeof(bytes);
    pack_input_file_close(&input);
    if (!ok) {
        return 0;
    }
    Texture3dstHeader header = texture_3dst_read_header(bytes);
    if (header.magic != TEXTURE_3DST_MAGIC || header.version != TEXTURE_3DST_VERSION || !header.width ||
        !header.height || header.storage_width > PACK_TEXTURE_DIMENSION_LIMIT ||
        header.storage_height > PACK_TEXTURE_DIMENSION_LIMIT || header.width > header.storage_width ||
        header.height > header.storage_height) {
        return 0;
    }
    void *control = native_json_value_insert_cstring(hud, name);
    if (!native_json_is_object(control) && !native_json_value_is_null(control)) {
        return 0;
    }
    if (!pack_json_set_string(control, "type", "image") || !pack_json_set_string(control, "texture", texture) ||
        !dimensions(control, &header)) {
        return 0;
    }
    relative[text_len(relative) - 5] = 0;
    if (!append_text_checked(relative, sizeof(relative), ".json") || !wt_fs_join(path, sizeof(path), root, relative)) {
        return 0;
    }
    NativeJsonValue metadata = {};
    int found = pack_json_read(path, &metadata);
    if (!found) {
        relative[text_len(relative) - 5] = 0;
        if (!append_text_checked(relative, sizeof(relative), ".bjson") ||
            !wt_fs_join(path, sizeof(path), root, relative)) {
            return 0;
        }
        found = pack_binary_json_read(path, &metadata);
    }
    if (found) {
        void *slice = pack_json_member(&metadata, "nineslice_size");
        if (slice && !native_json_value_is_null(slice)) {
            ok = pack_json_copy_member(control, "nineslice_size", slice);
        }
        pack_json_release(&metadata);
    }
    return ok;
}

int pack_hud_export(const char *root, const char *source, int binary, const PackExportStream *stream, u32 *size) {
    NativeJsonValue hud = {};
    int ok = binary ? pack_binary_json_read(source, &hud) : pack_json_read(source, &hud);
    ok = ok && native_json_is_object(&hud);
    if (ok && !pack_json_string(pack_json_member(&hud, "namespace"))) {
        ok = pack_json_set_string(&hud, "namespace", "hud");
    }
    ok = ok && progress_bar(root, &hud, "full_progress_bar", "textures/ui/experiencebarfull") &&
         progress_bar(root, &hud, "empty_progress_bar", "textures/ui/experiencebarempty") &&
         progress_bar(root, &hud, "progress_bar_nub", "textures/ui/experiencenub") &&
         pack_json_export(&hud, stream, size);
    pack_json_release(&hud);
    return ok;
}
