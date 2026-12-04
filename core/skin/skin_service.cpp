#include "skin/skin_native_views.h"
#include "skin_service.h"
#include "skin_geometry_batch.h"
#include "skin_picker_hooks.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../util/string_util.h"
#include "../../state.h"
#include "../../seams.h"

/* skin manifests and the pack index are small text files */
enum { SKIN_TEXT_MAX_BYTES = 65536 };

using StrCtorFn = void (*)(void *out, const char *text, void *scratch);
using StrDtorFn = void (*)(void *out);
using ResourceLocationCtorFn = void (*)(void *out, const char *path, int loader_id);
using SkinCtorFn = void *(*)(void *skin, const void *serializable_name, const void *display_name, u32 category,
                             const void *texture, u32 enabled, u32 outer_layer_geometry, float scale);
using SkinDtorFn = void *(*)(void *skin);
using SkinPackCtorFn = void *(*)(void *pack, int enabled, const void *serializable_name, const void *pack_header,
                                 int pack_type, void *skins);
using HeapAllocFn = void *(*)(u32 size, void *selector);
using ResourceFileCtorFn = void (*)(void *rf);
using ResourceFileDtorFn = void (*)(void *rf);
using ResourceFileOpenFn = int (*)(void *rf, const char *path);
using ResourceFileGetSizeFn = u32 (*)(void *rf);
using ResourceFileReadFn = int (*)(void *rf, void *buf, u32 size);

constinit static CustomSkinEntry s_custom_skins[NUMC3DS_MAX_CUSTOM_SKINS]{};
constinit static int s_custom_skin_count{};
static int s_hovered_skin_index = -1;
constinit static char s_models_ini_cache[2048]{};
constinit static int s_models_ini_loaded{};
constinit static void *s_dynamic_packs_loaded_repo{};
constinit static void *s_first_dynamic_skin{};
constinit static void *s_dynamic_packs[NUMC3DS_MAX_LOADED_PACKS]{};
constinit static unsigned s_dynamic_pack_count{};
constinit static u32 s_pack_skins_buf[NUMC3DS_MAX_PACK_SKINS][0x38 / sizeof(u32)]{};
constinit static u32 s_pack_picker_pack_indices[NUMC3DS_MAX_PACK_SKINS]{};
constinit static u32 s_pack_picker_skin_indices[NUMC3DS_MAX_PACK_SKINS]{};
constinit static u8 s_pack_picker_metadata_valid[NUMC3DS_MAX_PACK_SKINS]{};

static int skin_text_equal(const char *a, const char *b) {
    if (!a || !b) {
        return 0;
    }
    while (*a && *b) {
        if (*a++ != *b++) {
            return 0;
        }
    }
    return *a == *b;
}

static void remember_dynamic_pack(void *pack) {
    if (pack && s_dynamic_pack_count < NUMC3DS_MAX_LOADED_PACKS) {
        s_dynamic_packs[s_dynamic_pack_count] = pack;
        s_dynamic_pack_count++;
    }
}

u32 skin_hash_geometry_name(const char *name) {
    u32 h = 0;
    if (!name) {
        return 0;
    }
    for (unsigned i = 0; name[i]; i++) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c + 32);
        }
        h += static_cast<u32>(static_cast<signed char>(c));
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}

static int str_ends_with(const char *str, const char *suffix) {
    if (!str || !suffix) {
        return 0;
    }
    unsigned int str_len = text_len(str);
    unsigned int suf_len = text_len(suffix);
    if (str_len < suf_len) {
        return 0;
    }
    for (unsigned i = 0; i < suf_len; i++) {
        if (str[str_len - suf_len + i] != suffix[i]) {
            return 0;
        }
    }
    return 1;
}

static const char *skin_strstr(const char *haystack, const char *needle) {
    unsigned j;
    if (!haystack || !needle) {
        return nullptr;
    }
    if (!needle[0]) {
        return haystack;
    }
    for (unsigned i = 0; haystack[i]; i++) {
        for (j = 0; needle[j]; j++) {
            if (haystack[i + j] != needle[j]) {
                break;
            }
        }
        if (!needle[j]) {
            return &haystack[i];
        }
    }
    return nullptr;
}

static int join_path(char *out, unsigned cap, const char *dir, const char *file) {
    return wt_fs_join(out, cap, dir, file);
}

static void load_models_ini() {
    WtFsFile file;
    u32 read_bytes = 0;
    s_models_ini_cache[0] = '\0';
    s_models_ini_loaded = 1;

    if (wt_fs_open_file(NUMC3DS_MODELS_INI, 0, &file)) {
        wt_fs_read(&file, 0, s_models_ini_cache, sizeof(s_models_ini_cache) - 1, &read_bytes);
        s_models_ini_cache[read_bytes] = '\0';
        wt_fs_close_file(&file);
    }
}

static int query_model_ini(const char *skin_name) {
    char search_key[64];
    unsigned key_len = 0;
    if (!s_models_ini_loaded) {
        load_models_ini();
    }
    if (!skin_name || !skin_name[0]) {
        return SKIN_MODEL_REGULAR;
    }

    search_key[0] = '\0';
    append(search_key, sizeof(search_key), &key_len, skin_name);
    append(search_key, sizeof(search_key), &key_len, "=slim");

    if (skin_strstr(s_models_ini_cache, search_key)) {
        return SKIN_MODEL_SLIM;
    }

    return SKIN_MODEL_REGULAR;
}

static void save_models_ini() {
    WtFsFile file;
    char buffer[2048];
    unsigned offset = 0;

    buffer[0] = '\0';
    for (int i = 0; i < s_custom_skin_count; i++) {
        if (s_custom_skins[i].model_type == SKIN_MODEL_SLIM) {
            append(buffer, sizeof(buffer), &offset, s_custom_skins[i].name);
            append(buffer, sizeof(buffer), &offset, "=slim\n");
        } else if (s_custom_skins[i].model_type == SKIN_MODEL_REGULAR) {
            append(buffer, sizeof(buffer), &offset, s_custom_skins[i].name);
            append(buffer, sizeof(buffer), &offset, "=normal\n");
        }
    }

    wt_fs_delete_file(NUMC3DS_MODELS_INI);
    if (wt_fs_create_file(NUMC3DS_MODELS_INI, static_cast<long long>(offset))) {
        if (wt_fs_open_file(NUMC3DS_MODELS_INI, 1, &file)) {
            u32 written = 0;
            wt_fs_write(&file, 0, buffer, static_cast<u32>(offset), &written);
            wt_fs_close_file(&file);
        }
    }
    copy_text(s_models_ini_cache, buffer, sizeof(s_models_ini_cache) - 1);
}

int skin_service_init() {
    if (!wt_fs_mount_sdmc()) {
        return -1;
    }
    if (!wt_fs_mkdirs(NUMC3DS_SKINS_DIR)) {
        return -2;
    }
    if (!wt_fs_mkdirs(NUMC3DS_SKIN_PACKS_DIR)) {
        return -3;
    }
    return skin_service_scan_skins();
}

int skin_service_scan_skins() {
    WtFsDirectory dir;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int count = 0;
    char filename[128];
    char bjson_filename[128];
    char bjson_path[128];
    int is_dir;

    s_custom_skin_count = 0;
    load_models_ini();

    if (!wt_fs_open_directory(NUMC3DS_SKINS_DIR, &dir)) {
        return 0;
    }

    while (wt_fs_read_directory(&dir, entries, WT_FS_DIRECTORY_BATCH, &count) && count > 0) {
        for (int i = 0; i < count && s_custom_skin_count < NUMC3DS_MAX_CUSTOM_SKINS; i++) {
            if (wt_fs_entry_is_directory(&entries[i])) {
                continue;
            }
            if (!wt_fs_entry_name_utf8(&entries[i], filename, sizeof(filename))) {
                continue;
            }

            if (str_ends_with(filename, ".3dst")) {
                CustomSkinEntry *entry = &s_custom_skins[s_custom_skin_count];
                unsigned name_len = text_len(filename) - 5;

                if (name_len >= sizeof(entry->name)) {
                    name_len = sizeof(entry->name) - 1;
                }
                cp(entry->name, filename, name_len);
                entry->name[name_len] = '\0';

                if (!join_path(entry->texture_path, sizeof(entry->texture_path), NUMC3DS_SKINS_DIR, filename)) {
                    continue;
                }

                bjson_filename[0] = '\0';
                {
                    unsigned blen = 0;
                    append(bjson_filename, sizeof(bjson_filename), &blen, entry->name);
                    append(bjson_filename, sizeof(bjson_filename), &blen, ".bjson");
                }
                if (!join_path(bjson_path, sizeof(bjson_path), NUMC3DS_SKINS_DIR, bjson_filename)) {
                    continue;
                }

                if (wt_fs_exists(bjson_path, &is_dir) && !is_dir) {
                    unsigned glen = 0;
                    copy_text(entry->geometry_path, bjson_path, sizeof(entry->geometry_path) - 1);
                    entry->geometry_name[0] = '\0';
                    append(entry->geometry_name, sizeof(entry->geometry_name), &glen, "geometry.");
                    append(entry->geometry_name, sizeof(entry->geometry_name), &glen, entry->name);
                    entry->model_type = SKIN_MODEL_CUSTOM_3D;
                } else {
                    entry->geometry_path[0] = '\0';
                    entry->model_type = (str_ends_with(entry->name, "_Slim") || str_ends_with(entry->name, "_slim"))
                                            ? static_cast<int>(SKIN_MODEL_SLIM)
                                            : static_cast<u32>(query_model_ini(entry->name));
                    if (entry->model_type == SKIN_MODEL_SLIM) {
                        copy_text(entry->geometry_name, "geometry.humanoid.customSlim",
                                  sizeof(entry->geometry_name) - 1);
                    } else {
                        copy_text(entry->geometry_name, "geometry.humanoid.custom", sizeof(entry->geometry_name) - 1);
                    }
                }

                entry->is_valid = 1;
                entry->skin_instance = nullptr;
                entry->texture_ptr = nullptr;
                entry->geometry_ptr = nullptr;
                s_custom_skin_count++;
            }
        }
    }

    wt_fs_close_directory(&dir);
    return s_custom_skin_count;
}

int skin_service_get_count() {
    return s_custom_skin_count;
}

CustomSkinEntry *skin_service_get_entry(int index) {
    if (index < 0 || index >= s_custom_skin_count) {
        return nullptr;
    }
    return &s_custom_skins[index];
}

int skin_service_get_hovered_index() {
    return s_hovered_skin_index;
}

void skin_service_set_hovered_index(int index) {
    s_hovered_skin_index = index;
}

CustomSkinEntry *skin_service_get_hovered_entry() {
    if (s_hovered_skin_index < 0 || s_hovered_skin_index >= s_custom_skin_count) {
        return nullptr;
    }
    return &s_custom_skins[s_hovered_skin_index];
}

int skin_service_toggle_model(int index) {
    CustomSkinEntry *entry = skin_service_get_entry(index);
    if (!entry) {
        return -1;
    }

    if (entry->model_type == SKIN_MODEL_CUSTOM_3D) {
        return static_cast<int>(entry->model_type);
    }

    if (entry->model_type == SKIN_MODEL_REGULAR) {
        entry->model_type = SKIN_MODEL_SLIM;
        copy_text(entry->geometry_name, "geometry.humanoid.customSlim", sizeof(entry->geometry_name) - 1);
    } else {
        entry->model_type = SKIN_MODEL_REGULAR;
        copy_text(entry->geometry_name, "geometry.humanoid.custom", sizeof(entry->geometry_name) - 1);
    }

    save_models_ini();
    return static_cast<int>(entry->model_type);
}

const char *skin_service_get_model_name(int model_type) {
    switch (model_type) {
        case SKIN_MODEL_SLIM:
            return "Slim";
        case SKIN_MODEL_CUSTOM_3D:
            return "3D Custom";
        case SKIN_MODEL_REGULAR:
        default:
            return "Normal";
    }
}

static const char *json_find_key(const char *haystack, const char *key) {
    if (!haystack || !key) {
        return nullptr;
    }
    unsigned int klen = text_len(key);
    for (unsigned i = 0; haystack[i]; i++) {
        if (haystack[i] == '"') {
            unsigned j;
            for (j = 0; j < klen && haystack[i + 1 + j] == key[j]; j++)
                ;
            if (j == klen && haystack[i + 1 + klen] == '"') {
                const char *p = haystack + i + 2 + klen;
                while (*p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ':')) {
                    p++;
                }
                if (*p == '"') {
                    return p + 1;
                }
            }
        }
    }
    return nullptr;
}

static int json_extract_string_val(const char *haystack, const char *key, char *out, unsigned cap) {
    const char *p = json_find_key(haystack, key);
    unsigned len = 0;
    if (!p || !out || cap < 2) {
        return 0;
    }
    while (*p && *p != '"' && len + 1 < cap) {
        out[len++] = *p++;
    }
    out[len] = '\0';
    return len > 0;
}

static const char *json_next_object(const char *cursor, const char **out_start, const char **out_end) {
    const char *p = cursor;
    int depth = 0;
    const char *start = nullptr;
    if (!p) {
        return nullptr;
    }
    while (*p) {
        if (*p == '{') {
            if (depth == 0) {
                start = p;
            }
            depth++;
        } else if (*p == '}') {
            depth--;
            if (depth == 0 && start) {
                *out_start = start;
                *out_end = p + 1;
                return p + 1;
            }
        }
        p++;
    }
    return nullptr;
}

static int read_romfs_file(const char *path, char **bytes_out, u32 *length_out) {
    u32 file[6];
    if (!path || !bytes_out || !length_out || !s || !s->host.heap_alloc) {
        return 0;
    }
    zero(file, sizeof(file));
    *bytes_out = nullptr;
    *length_out = 0;
    reinterpret_cast<ResourceFileCtorFn>(SEAM_ResourceFile_constructor)(file);
    if (!reinterpret_cast<ResourceFileOpenFn>(SEAM_ResourceFile_open)(file, path)) {
        reinterpret_cast<ResourceFileDtorFn>(SEAM_ResourceFile_destructor)(file);
        return 0;
    }
    u32 size = reinterpret_cast<ResourceFileGetSizeFn>(SEAM_ResourceFile_getSize)(file);
    if (!size || size > SKIN_TEXT_MAX_BYTES) {
        reinterpret_cast<ResourceFileDtorFn>(SEAM_ResourceFile_destructor)(file);
        return 0;
    }
    char *bytes = static_cast<char *>(s->host.heap_alloc(size + 1));
    if (!bytes) {
        reinterpret_cast<ResourceFileDtorFn>(SEAM_ResourceFile_destructor)(file);
        return 0;
    }
    if (!reinterpret_cast<ResourceFileReadFn>(SEAM_ResourceFile_read)(file, bytes, size)) {
        reinterpret_cast<ResourceFileDtorFn>(SEAM_ResourceFile_destructor)(file);
        s->host.heap_free(bytes);
        return 0;
    }
    reinterpret_cast<ResourceFileDtorFn>(SEAM_ResourceFile_destructor)(file);
    bytes[size] = '\0';
    *bytes_out = bytes;
    *length_out = size;
    return 1;
}

static const char *next_pack_index_entry(const char *cursor, char *name, unsigned capacity) {
    unsigned length = 0;
    int valid = 1;
    if (!cursor || !name || capacity < 2) {
        return nullptr;
    }
    while (*cursor == '\r' || *cursor == '\n') {
        cursor++;
    }
    if (!*cursor) {
        return nullptr;
    }
    while (*cursor && *cursor != '\r' && *cursor != '\n') {
        char c = *cursor++;
        if (c == '/' || c == '\\' || c == ':') {
            valid = 0;
        }
        if (length + 1 < capacity) {
            name[length++] = c;
        } else {
            valid = 0;
        }
    }
    name[valid ? length : 0] = '\0';
    while (*cursor == '\r' || *cursor == '\n') {
        cursor++;
    }
    return cursor;
}

static const char *path_leaf(const char *path) {
    const char *leaf = path;
    const char *cursor = path;
    if (!path) {
        return nullptr;
    }
    while (*cursor) {
        if (*cursor == '/' || *cursor == '\\') {
            leaf = cursor + 1;
        }
        cursor++;
    }
    return *leaf ? leaf : path;
}

static int instantiate_pack_from_manifest(void *repo, const char *pack_name, const char *manifest_text,
                                          const char *tex_dir_prefix, int repository_type) {
    char pack_ser[64];
    char pack_hdr[64];
    const char *obj_start;
    const char *obj_end;
    unsigned skin_count = 0;
    u32 pack_ser_str = 0;
    u32 pack_ser_scratch = 0;
    u32 pack_hdr_str = 0;
    u32 pack_hdr_scratch = 0;
    u32 skin_ser_names[NUMC3DS_MAX_PACK_SKINS];
    u32 skin_disp_names[NUMC3DS_MAX_PACK_SKINS];
    struct {
        void *begin;
        u32 count;
    } span;

    if (!repo || !manifest_text) {
        return 0;
    }

    if (!json_extract_string_val(manifest_text, "serialize_name", pack_ser, sizeof(pack_ser))) {
        if (!pack_name || !pack_name[0]) {
            return 0;
        }
        copy_text(pack_ser, pack_name, sizeof(pack_ser) - 1);
    }
    unsigned int j;
    for (j = 0; pack_ser[j]; j++) {
        if (pack_ser[j] == '_') {
            pack_ser[j] = '-';
        }
    }

    if (!json_extract_string_val(manifest_text, "localization_name", pack_hdr, sizeof(pack_hdr))) {
        copy_text(pack_hdr, pack_ser, sizeof(pack_hdr) - 1);
    }

    unsigned int pack_index = SKIN_REPOSITORY_CUSTOM;
    int pack_enabled = 1;
    if (repository_type == SKIN_REPOSITORY_DLC) {
        /* the retail records remain authoritative for catalog position,
           ownership visibility and each skin's free/trial state */
        skin_picker_resolve_pack_metadata(repo, pack_ser, &pack_index, &pack_enabled);
    }

    const char *skins_array_start = skin_strstr(manifest_text, "\"skins\"");
    if (!skins_array_start) {
        return 0;
    }
    while (*skins_array_start && *skins_array_start != '[') {
        skins_array_start++;
    }
    if (!*skins_array_start) {
        return 0;
    }

    const char *cursor = skins_array_start + 1;
    while (skin_count < NUMC3DS_MAX_PACK_SKINS) {
        char item_buf[512];
        char s_loc[64];
        char s_geom[64];
        char s_tex[64];
        char tex_base[64];
        char full_tex_path[128];
        u32 texture_loc[0x14 / sizeof(u32)];
        int skin_enabled = 1;
        unsigned picker_pack_index = 0;
        unsigned picker_skin_index = skin_count;

        cursor = json_next_object(cursor, &obj_start, &obj_end);
        if (!cursor || !obj_start || !obj_end) {
            break;
        }

        unsigned int item_len = static_cast<unsigned>(obj_end - obj_start);
        if (item_len >= sizeof(item_buf)) {
            item_len = sizeof(item_buf) - 1;
        }
        cp(item_buf, obj_start, item_len);
        item_buf[item_len] = '\0';

        if (!json_extract_string_val(item_buf, "localization_name", s_loc, sizeof(s_loc))) {
            continue;
        }
        if (!json_extract_string_val(item_buf, "geometry", s_geom, sizeof(s_geom))) {
            continue;
        }
        if (!json_extract_string_val(item_buf, "texture", s_tex, sizeof(s_tex))) {
            continue;
        }

        copy_text(tex_base, s_tex, sizeof(tex_base) - 1);
        unsigned int tlen = text_len(tex_base);
        if (tlen > 5 && str_ends_with(tex_base, ".3dst")) {
            tex_base[tlen - 5] = '\0';
        } else if (tlen > 4 && str_ends_with(tex_base, ".png")) {
            tex_base[tlen - 4] = '\0';
        }

        full_tex_path[0] = '\0';
        {
            unsigned plen = 0;
            append(full_tex_path, sizeof(full_tex_path), &plen, tex_dir_prefix);
            append(full_tex_path, sizeof(full_tex_path), &plen, "/");
            append(full_tex_path, sizeof(full_tex_path), &plen, tex_base);
            append(full_tex_path, sizeof(full_tex_path), &plen, ".png");
        }

        u32 scratch = 0;
        /* SkinPack_ctor adds the pack prefix via Skin_setSkinPack */
        reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&skin_ser_names[skin_count], tex_base, &scratch);
        scratch = 0;
        reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&skin_disp_names[skin_count], s_loc, &scratch);

        zero(texture_loc, sizeof(texture_loc));
        reinterpret_cast<ResourceLocationCtorFn>(SEAM_ResourceLocation_ctor)(texture_loc, full_tex_path, 1);

        s_pack_picker_metadata_valid[skin_count] = 0;
        if (repository_type == SKIN_REPOSITORY_DLC &&
            skin_picker_resolve_skin_metadata(repo, pack_ser, tex_base, s_loc, &picker_pack_index, &picker_skin_index,
                                              &pack_enabled, &skin_enabled)) {
            pack_index = picker_pack_index;
            s_pack_picker_pack_indices[skin_count] = picker_pack_index;
            s_pack_picker_skin_indices[skin_count] = picker_skin_index;
            s_pack_picker_metadata_valid[skin_count] = 1;
        } else if (repository_type == SKIN_REPOSITORY_DLC) {
            /* retail manifest skins require a matching entitlement record, custom SD packs use their own
               ownership path */
            skin_enabled = 0;
        }
        u32 category = skin_hash_geometry_name(s_geom);
        reinterpret_cast<SkinCtorFn>(SEAM_Skin_ctor)(s_pack_skins_buf[skin_count], &skin_ser_names[skin_count],
                                                     &skin_disp_names[skin_count], category, texture_loc, skin_enabled,
                                                     0, 1.0f);
        skin_count++;
    }

    if (!skin_count) {
        return 0;
    }

    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&pack_ser_str, pack_ser, &pack_ser_scratch);
    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&pack_hdr_str, pack_hdr, &pack_hdr_scratch);

    span.begin = s_pack_skins_buf[0];
    span.count = skin_count;

    void *pack = reinterpret_cast<HeapAllocFn>(SEAM_Heap_allocWithSelector)(
        0x38, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (pack) {
        int pack_type =
            repository_type == SKIN_REPOSITORY_CUSTOM ? SKIN_REPOSITORY_CUSTOM : static_cast<int>(pack_index);
        reinterpret_cast<SkinPackCtorFn>(SEAM_SkinPack_ctor)(pack, pack_enabled, &pack_ser_str, &pack_hdr_str,
                                                             pack_type, &span);
        u8 *copied_skins = static_cast<SkinPackNativeView *>(pack)->skins_begin;
        if (repository_type == SKIN_REPOSITORY_DLC && copied_skins) {
            for (j = 0; j < skin_count; j++) {
                u8 *copied_skin = copied_skins + j * 0x38;
                if (!s_pack_picker_metadata_valid[j]) {
                    continue;
                }
                *reinterpret_cast<u32 *>(copied_skin + 4) = s_pack_picker_pack_indices[j];
                *reinterpret_cast<u32 *>(copied_skin + 8) = s_pack_picker_skin_indices[j];
            }
        }
        if (!s_first_dynamic_skin) {
            s_first_dynamic_skin = copied_skins;
        }
        remember_dynamic_pack(pack);
        if (repository_type == SKIN_REPOSITORY_CUSTOM) {
            skin_picker_register_custom_pack(repo, pack);
        } else {
            skin_picker_append_pack(repo, pack, repository_type);
        }
    }

    reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&pack_ser_str);
    reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&pack_hdr_str);
    for (j = 0; j < skin_count; j++) {
        reinterpret_cast<SkinDtorFn>(SEAM_Skin_dtor)(s_pack_skins_buf[j]);
        reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&skin_ser_names[j]);
        reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&skin_disp_names[j]);
    }

    return pack != nullptr;
}

static void load_romfs_skin_packs(void *repo) {
    char *index_bytes = nullptr;
    u32 index_length = 0;
    if (!read_romfs_file(NUMC3DS_ROMFS_SKIN_PACKS_DIR "/pack-index.txt", &index_bytes, &index_length) || !index_bytes) {
        return;
    }

    const char *cursor = index_bytes;
    for (;;) {
        char pack_name[64];
        char manifest_path[128];
        char tex_dir[128];
        char *manifest_bytes = nullptr;
        u32 manifest_len = 0;
        const char *next = next_pack_index_entry(cursor, pack_name, sizeof(pack_name));
        if (!next) {
            break;
        }
        cursor = next;
        if (!pack_name[0]) {
            continue;
        }

        manifest_path[0] = '\0';
        unsigned int plen = 0;
        append(manifest_path, sizeof(manifest_path), &plen, NUMC3DS_ROMFS_SKIN_PACKS_DIR "/");
        append(manifest_path, sizeof(manifest_path), &plen, pack_name);
        append(manifest_path, sizeof(manifest_path), &plen, "/skins.json");

        tex_dir[0] = '\0';
        plen = 0;
        append(tex_dir, sizeof(tex_dir), &plen, NUMC3DS_ROMFS_SKIN_PACKS_DIR "/");
        append(tex_dir, sizeof(tex_dir), &plen, pack_name);

        if (read_romfs_file(manifest_path, &manifest_bytes, &manifest_len) && manifest_bytes) {
            instantiate_pack_from_manifest(repo, pack_name, manifest_bytes, tex_dir, SKIN_REPOSITORY_DLC);
            s->host.heap_free(manifest_bytes);
        }
    }
    s->host.heap_free(index_bytes);
}

static void load_sdmc_skin_packs(void *repo) {
    WtFsDirectory dir;
    WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
    int count = 0;
    char dirname[128];
    char manifest_path[256];
    char geom_path[256];
    char tex_dir[256];
    int is_dir;

    if (!wt_fs_open_directory(NUMC3DS_SKIN_PACKS_DIR, &dir)) {
        return;
    }

    while (wt_fs_read_directory(&dir, entries, WT_FS_DIRECTORY_BATCH, &count) && count > 0) {
        for (int i = 0; i < count; i++) {
            char *manifest_bytes = nullptr;
            u32 manifest_len = 0;

            if (!wt_fs_entry_is_directory(&entries[i])) {
                continue;
            }
            if (!wt_fs_entry_name_utf8(&entries[i], dirname, sizeof(dirname))) {
                continue;
            }

            manifest_path[0] = '\0';
            unsigned int plen = 0;
            append(manifest_path, sizeof(manifest_path), &plen, NUMC3DS_SKIN_PACKS_DIR "/");
            append(manifest_path, sizeof(manifest_path), &plen, dirname);
            append(manifest_path, sizeof(manifest_path), &plen, "/skins.json");

            if (!wt_fs_exists(manifest_path, &is_dir) || is_dir) {
                continue;
            }

            geom_path[0] = '\0';
            plen = 0;
            append(geom_path, sizeof(geom_path), &plen, NUMC3DS_SKIN_PACKS_DIR "/");
            append(geom_path, sizeof(geom_path), &plen, dirname);
            append(geom_path, sizeof(geom_path), &plen, "/geometry.json");
            if (wt_fs_exists(geom_path, &is_dir) && !is_dir) {
                skin_geometry_batch_load(geom_path);
            }

            tex_dir[0] = '\0';
            plen = 0;
            append(tex_dir, sizeof(tex_dir), &plen, NUMC3DS_SKIN_PACKS_DIR "/");
            append(tex_dir, sizeof(tex_dir), &plen, dirname);

            if (wt_fs_read_text(manifest_path, SKIN_TEXT_MAX_BYTES, &manifest_bytes, &manifest_len) && manifest_bytes) {
                instantiate_pack_from_manifest(repo, dirname, manifest_bytes, tex_dir, SKIN_REPOSITORY_CUSTOM);
                s->host.heap_free(manifest_bytes);
            }
        }
    }

    wt_fs_close_directory(&dir);
}

static void load_sdmc_loose_skins(void *repo) {
    int count;
    u32 scratch;
    char serialized_name[48];
    char texture_resource_path[96];
    u32 skin_ser_names[NUMC3DS_MAX_CUSTOM_SKINS];
    u32 skin_disp_names[NUMC3DS_MAX_CUSTOM_SKINS];
    u32 pack_ser_str = 0;
    u32 pack_hdr_str = 0;
    struct {
        void *begin;
        u32 count;
    } span;

    count = skin_service_scan_skins();
    if (count <= 0) {
        return;
    }
    if (count > NUMC3DS_MAX_CUSTOM_SKINS) {
        count = NUMC3DS_MAX_CUSTOM_SKINS;
    }

    for (int i = 0; i < count; i++) {
        CustomSkinEntry *entry = skin_service_get_entry(i);
        u32 texture[0x14 / sizeof(u32)];
        u32 category;

        if (!entry || !entry->is_valid) {
            continue;
        }

        serialized_name[0] = '\0';
        {
            unsigned slen = 0;
            for (unsigned int j = 0; entry->name[j] && slen + 1 < sizeof(serialized_name); j++) {
                serialized_name[slen++] = entry->name[j] == '_' ? '-' : entry->name[j];
            }
            serialized_name[slen] = '\0';
        }

        scratch = 0;
        reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&skin_ser_names[i], serialized_name, &scratch);
        scratch = 0;
        reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&skin_disp_names[i], entry->name, &scratch);

        copy_text(texture_resource_path, entry->texture_path, sizeof(texture_resource_path) - 1);
        unsigned int tlen = text_len(texture_resource_path);
        if (tlen > 5 && str_ends_with(texture_resource_path, ".3dst")) {
            texture_resource_path[tlen - 4] = 'p';
            texture_resource_path[tlen - 3] = 'n';
            texture_resource_path[tlen - 2] = 'g';
            texture_resource_path[tlen - 1] = '\0';
        }

        zero(texture, sizeof(texture));
        reinterpret_cast<ResourceLocationCtorFn>(SEAM_ResourceLocation_ctor)(texture, texture_resource_path, 1);

        if (entry->model_type == SKIN_MODEL_CUSTOM_3D) {
            char json_path[128];
            category = skin_hash_geometry_name(entry->geometry_name);
            copy_text(json_path, entry->geometry_path, sizeof(json_path) - 1);
            unsigned int plen = text_len(json_path);
            if (plen > 6 && str_ends_with(json_path, ".bjson")) {
                json_path[plen - 6] = '.';
                json_path[plen - 5] = 'j';
                json_path[plen - 4] = 's';
                json_path[plen - 3] = 'o';
                json_path[plen - 2] = 'n';
                json_path[plen - 1] = '\0';
            }
            skin_geometry_batch_load(json_path);
        } else if (entry->model_type == SKIN_MODEL_SLIM) {
            category = 0xf28d5423u;
        } else {
            category = 0xc0bfc9b3u;
        }

        reinterpret_cast<SkinCtorFn>(SEAM_Skin_ctor)(s_pack_skins_buf[i], &skin_ser_names[i], &skin_disp_names[i],
                                                     category, texture, 1, 0, 1.0f);
    }

    scratch = 0;
    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&pack_ser_str, path_leaf(NUMC3DS_SKINS_DIR), &scratch);
    scratch = 0;
    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&pack_hdr_str, NUMC3DS_SKIN_PACK_NAME, &scratch);

    span.begin = s_pack_skins_buf[0];
    span.count = static_cast<u32>(count);
    void *pack = reinterpret_cast<HeapAllocFn>(SEAM_Heap_allocWithSelector)(
        0x38, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (pack) {
        reinterpret_cast<SkinPackCtorFn>(SEAM_SkinPack_ctor)(pack, 1, &pack_ser_str, &pack_hdr_str,
                                                             SKIN_REPOSITORY_CUSTOM, &span);
        u8 *copied_skins = static_cast<SkinPackNativeView *>(pack)->skins_begin;
        if (!s_first_dynamic_skin) {
            s_first_dynamic_skin = copied_skins;
        }
        remember_dynamic_pack(pack);
        if (copied_skins) {
            for (int i = 0; i < count; i++) {
                CustomSkinEntry *entry = skin_service_get_entry(i);
                if (entry && entry->is_valid) {
                    entry->skin_instance = copied_skins + i * 0x38;
                }
            }
        }
        skin_picker_register_custom_pack(repo, pack);
    }

    reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&pack_ser_str);
    reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&pack_hdr_str);
    for (int i = 0; i < count; i++) {
        reinterpret_cast<SkinDtorFn>(SEAM_Skin_dtor)(s_pack_skins_buf[i]);
        reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&skin_ser_names[i]);
        reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&skin_disp_names[i]);
    }
}

int skin_service_load_all_dynamic_packs(void *repo) {
    if (!repo) {
        return 0;
    }
    if (repo == s_dynamic_packs_loaded_repo) {
        return 1;
    }
    s_dynamic_packs_loaded_repo = repo;
    s_first_dynamic_skin = nullptr;
    s_dynamic_pack_count = 0;

    void *skin_geom_group = static_cast<SkinRepositoryView *>(repo)->geometry_group;
    load_romfs_skin_packs(repo);
    skin_geometry_batch_begin(skin_geom_group, NUMC3DS_MAX_SD_GEOMETRY_FILES);
    load_sdmc_skin_packs(repo);
    load_sdmc_loose_skins(repo);
    skin_geometry_batch_finish();

    return s_first_dynamic_skin != nullptr;
}

void *skin_service_get_first_dynamic_skin() {
    return s_first_dynamic_skin;
}

static void *find_dynamic_skin_text(const char *wanted) {
    if (!wanted) {
        return nullptr;
    }
    for (unsigned pack_index = 0; pack_index < s_dynamic_pack_count; pack_index++) {
        u8 *skin = static_cast<SkinPackNativeView *>(s_dynamic_packs[pack_index])->skins_begin;
        u8 *end = static_cast<SkinPackNativeView *>(s_dynamic_packs[pack_index])->skins_end;
        while (skin && skin < end) {
            const char *serialized = reinterpret_cast<SkinNativeView *>(skin)->name;
            if (skin_text_equal(serialized, wanted)) {
                return skin;
            }
            skin += 0x38;
        }
    }
    return nullptr;
}

void *skin_service_find_dynamic_skin(const void *name_obj) {
    return find_dynamic_skin_text(name_obj ? *static_cast<const char *const *>(name_obj) : nullptr);
}
