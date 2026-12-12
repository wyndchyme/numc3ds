#include "skin/skin_native_views.h"
#include "remote_skin_service.h"
#include "skin_picker_hooks.h"
#include "skin_service.h"
#include "skin_wire.h"
#include "skin_types.h"
#include "skin_geometry_batch.h"
#include "../util/string_util.h"
#include "../util/binary_json_limits.h"
#include "../world_transfer/world_transfer_fs.h"
#include "../commands/native_types.h"
#include "../../state.h"
#include "../../seams.h"
#include "../../diagnostics/network/cape_trace.h"

using StrCtorFn = void (*)(void *out, const char *text, void *scratch);
using StrDtorFn = void (*)(void *out);
using ResourceLocationCtorFn = void (*)(void *out, const char *path, int loader_id);
using SkinCtorFn = void *(*)(void *skin, const void *serializable_name, const void *display_name, u32 category,
                             const void *texture, u32 enabled, u32 outer_layer_geometry, float scale);
using SkinDtorFn = void *(*)(void *skin);
using SkinInfoGetModelFn = void *(*)(void *skin_info);
using SkinRepositoryGetSkinFn = void *(*)(void *repo, const NativeGstdString *skin_name);
using SkinInfoResolveSkinFn = void (*)(void *skin_info);
using SkinInfoSetSkinIdFn = void (*)(void *skin_info, u32 category, u32 cape_geometry);
using GetObjectFn = void *(*)(void *);

enum {
    REMOTE_SKIN_MAX_SLOTS = 256,
    REMOTE_SKIN_3DST_MAX = 0x20 + 64 * 64 * 4,
    REMOTE_CAPE_3DST_MAX = 0x20 + SKIN_CAPE_RGBA_LENGTH,
    REMOTE_CAPE_PATH_MAX = 96,
    REMOTE_GEOMETRY_BYTE_LIMIT = 1024 * 1024,
    REMOTE_SKIN_NAME_LIMIT = 256
};

struct RemoteSkinSlot {
    char uuid_hex[33];
    char registered_name[48];
    u32 content_hash;
    u32 native_skin[0x38 / sizeof(u32)];
    u32 skin_name_str;
    u32 skin_name_scratch;
    u32 display_name_str;
    u32 wire_skin_id_str;
    u32 display_name_scratch;
    u32 texture_location[0x14 / sizeof(u32)];
    int has_cape; /* the texture is NUMC3DS_SKINS_DIR/remote/<registered_name>_cape.png, see cape_texture_path */
    int is_valid;
};

/* SkinInfo (one per player): resolveSkin (0x1EBE8C) looks up wanted_name when it differs from current_name, then
   setSkinId (0x1EBAE0) rebuilds the model unless category is unchanged. CPlayerRenderer draws a cape when
   cape_geometry is non-zero, textured from cape_texture (a SharedString path). */
struct SkinInfoCapeView {
    u8 reserved00[0x4];
    NativeGstdString wanted_name;
    NativeGstdString current_name;
    u8 reserved0c[0x30 - 0x0C];
    u32 category;
    u32 cape_geometry;
    NativeGstdString cape_texture;
};
static_assert(offsetof(SkinInfoCapeView, wanted_name) == 0x4, "SkinInfoCapeView.wanted_name");
static_assert(offsetof(SkinInfoCapeView, current_name) == 0x8, "SkinInfoCapeView.current_name");
static_assert(offsetof(SkinInfoCapeView, category) == 0x30, "SkinInfoCapeView.category");
static_assert(offsetof(SkinInfoCapeView, cape_geometry) == 0x34, "SkinInfoCapeView.cape_geometry");
static_assert(offsetof(SkinInfoCapeView, cape_texture) == 0x38, "SkinInfoCapeView.cape_texture");

constinit static RemoteSkinSlot *s_remote_slots{};
constinit static u32 s_remote_slot_count{};
constinit static u32 s_remote_geometry_bytes{};
constinit static NuMC3DS_Hook s_skin_repo_get_skin_hook{};
constinit static NuMC3DS_Hook s_skin_info_get_model_hook{};
constinit static NuMC3DS_Hook s_skin_info_resolve_hook{};
/* the local player's cape: it draws from its own SkinInfo (its selected skin), not from its PlayerList entry.
   s_local_cape_dirty: a new cape (or none) waits for the local SkinInfo's next resolve, s_local_target caches which
   SkinInfo that is while waiting, s_local_cape_applied: the local model currently has our cape */
constinit static char s_local_cape_name[48]{};
constinit static int s_local_cape_dirty{};
constinit static int s_local_cape_applied{};
constinit static SkinInfoCapeView *s_local_target{};

static_assert(sizeof(NUMC3DS_SKINS_DIR "/remote/") - 1 + 40 + sizeof("_cape.png") <= REMOTE_CAPE_PATH_MAX,
              "cape texture path fits its buffers");

const char *remote_skin_service_wire_id(const void *skin) {
    for (u32 i = 0; i < s_remote_slot_count; i++) {
        RemoteSkinSlot *slot = &s_remote_slots[i];
        if (slot->is_valid && skin == slot->native_skin) {
            return reinterpret_cast<const char *>(slot->wire_skin_id_str);
        }
    }
    return nullptr;
}

static void format_uuid_hex(const u8 *uuid, char *out_hex) {
    static const char hex_chars[] = "0123456789abcdef";
    for (int i = 0; i < 16; i++) {
        out_hex[i * 2] = hex_chars[(uuid[i] >> 4) & 0x0Fu];
        out_hex[i * 2 + 1] = hex_chars[uuid[i] & 0x0Fu];
    }
    out_hex[32] = '\0';
}

static void format_u32_hex(u32 value, char *out_hex) {
    static const char hex_chars[] = "0123456789abcdef";
    for (int index = 0; index < 8; index++) {
        out_hex[index] = hex_chars[(value >> (28 - index * 4)) & 0x0Fu];
    }
    out_hex[8] = '\0';
}

static void cape_texture_path(const char *registered_name, char *out, u32 capacity);

static u32 hash_skin_content(const char *skin_id, const u8 *rgba_bytes, u32 rgba_len, const char *geometry_name,
                             const u8 *geometry_data, u32 geometry_data_len, const u8 *cape_rgba, u32 cape_len) {
    u32 hash = 2166136261u;
    if (skin_id) {
        for (u32 index = 0; skin_id[index]; index++) {
            hash ^= static_cast<u8>(skin_id[index]);
            hash *= 16777619u;
        }
    }
    if (geometry_name) {
        for (u32 index = 0; geometry_name[index]; index++) {
            hash ^= static_cast<u8>(geometry_name[index]);
            hash *= 16777619u;
        }
    }
    for (u32 index = 0; index < rgba_len; index++) {
        hash ^= rgba_bytes[index];
        hash *= 16777619u;
    }
    for (u32 index = 0; index < cape_len; index++) {
        hash ^= cape_rgba[index];
        hash *= 16777619u;
    }
    for (u32 index = 0; geometry_data && index < geometry_data_len; index++) {
        hash ^= geometry_data[index];
        hash *= 16777619u;
    }
    return hash;
}

static void string_concat(char *dst, unsigned max_size, const char *src) {
    unsigned dst_len = text_len(dst);
    unsigned i = 0;
    if (dst_len >= max_size) {
        return;
    }
    while (src && src[i] && (dst_len + i + 1 < max_size)) {
        dst[dst_len + i] = src[i];
        i++;
    }
    dst[dst_len + i] = '\0';
}

static int compare_mem(const char *a, const char *b, u32 len) {
    for (u32 i = 0; i < len; i++) {
        if (static_cast<u8>(a[i]) != static_cast<u8>(b[i])) {
            return static_cast<int>(static_cast<u8>(a[i]) - static_cast<u8>(b[i]));
        }
    }
    return 0;
}

static int skin_name_equals(const void *skin, const char *wanted) {
    if (!skin || !wanted) {
        return 0;
    }
    const char *actual = static_cast<const SkinNativeView *>(skin)->name;
    if (!actual) {
        return 0;
    }
    while (*actual && *wanted) {
        if (*actual++ != *wanted++) {
            return 0;
        }
    }
    return *actual == *wanted;
}

static void *find_local_skin_by_id(void *repo, const char *skin_id) {
    SkinRepositoryGetSkinFn original = reinterpret_cast<SkinRepositoryGetSkinFn>(s_skin_repo_get_skin_hook.trampoline);
    NativeGstdString native_id;
    u32 scratch = 0;
    void *skin = nullptr;

    if (!skin_id || !skin_id[0]) {
        return nullptr;
    }
    zero(&native_id, sizeof(native_id));
    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&native_id, skin_id, &scratch);

    /* check SkinRepository first so retail skins keep their native model data, then fall back to injected packs
       either way, only take a skin whose serialized name matches the SkinId */
    if (repo && original) {
        skin = original(repo, &native_id);
        if (!skin_name_equals(skin, skin_id)) {
            skin = nullptr;
        }
    }
    if (!skin) {
        skin = skin_service_find_dynamic_skin(&native_id);
        if (!skin_name_equals(skin, skin_id)) {
            skin = nullptr;
        }
    }

    if (native_id.handle) {
        reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&native_id);
    }
    return skin;
}

static void *fallback_skin_for_repo(void *repo) {
    void *skin = find_local_skin_by_id(repo, "Standard_Steve");
    if (!skin) {
        skin = find_local_skin_by_id(repo, "Standard_Alex");
    }
    return skin;
}

static void *fallback_skin() {
    return fallback_skin_for_repo(skin_picker_get_repository());
}

void *remote_skin_service_find(const char *name, u32 name_len) {
    if (!name || !name_len || !s_remote_slots) {
        return nullptr;
    }
    for (u32 i = 0; i < s_remote_slot_count; i++) {
        RemoteSkinSlot *slot = &s_remote_slots[i];
        if (slot->is_valid) {
            u32 slot_len = text_len(slot->registered_name);
            if (slot_len == name_len && compare_mem(slot->registered_name, name, name_len) == 0) {
                return slot->native_skin;
            }
        }
    }
    return nullptr;
}

int remote_skin_service_register(const u8 *uuid_16, const char *skin_id, const u8 *rgba_bytes, u32 rgba_len,
                                 const char *geometry_name, const u8 *geometry_data, u32 geometry_data_len,
                                 const u8 *cape_rgba, u32 cape_rgba_len, char *out_registered_name,
                                 u32 out_capacity) {
    char uuid_hex[33];
    char reg_name[41];
    char file_path[128];
    char png_path[128];
    u32 width = 64u;
    u32 height;
    u32 category;
    u32 outer_layer_geometry = 0;
    float scale = 1.0f;
    u32 encoded_len = 0;
    WtFsFile file;

    if (!uuid_16 || !rgba_bytes || !out_registered_name || out_capacity < sizeof(reg_name)) {
        return 0;
    }
    if ((skin_id && text_len(skin_id) > REMOTE_SKIN_NAME_LIMIT) ||
        (geometry_name && text_len(geometry_name) > REMOTE_SKIN_NAME_LIMIT)) {
        return 0;
    }
    if (rgba_len == 8192u) {
        height = 32u;
    } else if (rgba_len == 16384u) {
        height = 64u;
    } else {
        return 0;
    }
    if (cape_rgba_len && (!cape_rgba || cape_rgba_len != SKIN_CAPE_RGBA_LENGTH)) {
        return 0;
    }
    if (!cape_rgba) {
        cape_rgba_len = 0;
    }

    format_uuid_hex(uuid_16, uuid_hex);
    u32 content_hash = hash_skin_content(skin_id, rgba_bytes, rgba_len, geometry_name, geometry_data,
                                         geometry_data_len, cape_rgba, cape_rgba_len);
    copy_text(reg_name, uuid_hex, sizeof(reg_name) - 1);
    format_u32_hex(content_hash, reg_name + 32);

    /* entities with the same skin share one slot, so a server's holograms and NPCs
       write their skin to the SD card once instead of once per spawned entity */
    for (u32 i = 0; i < s_remote_slot_count; i++) {
        RemoteSkinSlot *existing = &s_remote_slots[i];
        if (existing->is_valid && existing->content_hash == content_hash) {
            copy_text(out_registered_name, existing->registered_name, out_capacity - 1);
            return 1;
        }
    }
    if (s_remote_slot_count >= REMOTE_SKIN_MAX_SLOTS || !s || !s->host.heap_alloc || !s->host.heap_free) {
        return 0;
    }
    if (geometry_data_len && (geometry_data_len > REMOTE_GEOMETRY_BYTE_LIMIT - s_remote_geometry_bytes ||
                              !binary_json_limits_validate(geometry_data, geometry_data_len))) {
        return 0;
    }
    if (!s_remote_slots) {
        s_remote_slots =
            static_cast<RemoteSkinSlot *>(s->host.heap_alloc(REMOTE_SKIN_MAX_SLOTS * sizeof(*s_remote_slots)));
        if (!s_remote_slots) {
            return 0;
        }
        zero(s_remote_slots, REMOTE_SKIN_MAX_SLOTS * sizeof(*s_remote_slots));
    }

    u8 *encoded_3dst = static_cast<u8 *>(s->host.heap_alloc(REMOTE_SKIN_3DST_MAX));
    if (!encoded_3dst) {
        return 0;
    }
    if (!skin_wire_encode_3dst(rgba_bytes, width, height, encoded_3dst, REMOTE_SKIN_3DST_MAX, &encoded_len)) {
        s->host.heap_free(encoded_3dst);
        return 0;
    }

    if (!wt_fs_mkdirs(NUMC3DS_SKINS_DIR "/remote")) {
        s->host.heap_free(encoded_3dst);
        return 0;
    }

    file_path[0] = '\0';
    string_concat(file_path, sizeof(file_path), NUMC3DS_SKINS_DIR "/remote/");
    string_concat(file_path, sizeof(file_path), reg_name);
    string_concat(file_path, sizeof(file_path), ".3dst");

    wt_fs_delete_file(file_path);
    if (!wt_fs_create_file(file_path, static_cast<long long>(encoded_len)) || !wt_fs_open_file(file_path, 1, &file)) {
        s->host.heap_free(encoded_3dst);
        return 0;
    }
    {
        u32 written = 0;
        int write_ok = wt_fs_write(&file, 0, encoded_3dst, encoded_len, &written) && written == encoded_len;
        wt_fs_close_file(&file);
        s->host.heap_free(encoded_3dst);
        if (!write_ok) {
            wt_fs_delete_file(file_path);
            return 0;
        }
    }

    char cape_png_path[REMOTE_CAPE_PATH_MAX];
    cape_png_path[0] = '\0';
    if (cape_rgba_len) {
        char cape_file_path[REMOTE_CAPE_PATH_MAX];
        u8 *encoded_cape = static_cast<u8 *>(s->host.heap_alloc(REMOTE_CAPE_3DST_MAX));
        u32 cape_encoded_len = 0;
        cape_file_path[0] = '\0';
        string_concat(cape_file_path, sizeof(cape_file_path), NUMC3DS_SKINS_DIR "/remote/");
        string_concat(cape_file_path, sizeof(cape_file_path), reg_name);
        string_concat(cape_file_path, sizeof(cape_file_path), "_cape.3dst");
        /* a cape that fails to save only loses the cape, the skin itself still registers */
        if (encoded_cape && skin_wire_encode_3dst(cape_rgba, SKIN_CAPE_WIDTH, SKIN_CAPE_HEIGHT, encoded_cape,
                                                  REMOTE_CAPE_3DST_MAX, &cape_encoded_len)) {
            wt_fs_delete_file(cape_file_path);
            if (wt_fs_create_file(cape_file_path, static_cast<long long>(cape_encoded_len)) &&
                wt_fs_open_file(cape_file_path, 1, &file)) {
                u32 written = 0;
                int write_ok = wt_fs_write(&file, 0, encoded_cape, cape_encoded_len, &written) &&
                               written == cape_encoded_len;
                wt_fs_close_file(&file);
                if (write_ok) {
                    cape_texture_path(reg_name, cape_png_path, sizeof(cape_png_path));
                } else {
                    wt_fs_delete_file(cape_file_path);
                }
            }
        }
        if (encoded_cape) {
            s->host.heap_free(encoded_cape);
        }
    }

    if (geometry_data && geometry_data_len > 0) {
        char geom_path[128];
        char json_path[128];
        geom_path[0] = '\0';
        string_concat(geom_path, sizeof(geom_path), NUMC3DS_SKINS_DIR "/remote/");
        string_concat(geom_path, sizeof(geom_path), reg_name);
        string_concat(geom_path, sizeof(geom_path), ".bjson");

        json_path[0] = '\0';
        string_concat(json_path, sizeof(json_path), NUMC3DS_SKINS_DIR "/remote/");
        string_concat(json_path, sizeof(json_path), reg_name);
        string_concat(json_path, sizeof(json_path), ".json");

        wt_fs_delete_file(geom_path);
        if (wt_fs_create_file(geom_path, static_cast<long long>(geometry_data_len)) &&
            wt_fs_open_file(geom_path, 1, &file)) {
            u32 written = 0;
            int write_ok =
                wt_fs_write(&file, 0, reinterpret_cast<const char *>(geometry_data), geometry_data_len, &written) &&
                written == geometry_data_len;
            wt_fs_close_file(&file);
            if (write_ok) {
                void *repo = skin_picker_get_repository();
                void *skin_geom_group = repo ? static_cast<SkinRepositoryView *>(repo)->geometry_group : nullptr;
                if (skin_geom_group) {
                    skin_geometry_batch_begin(skin_geom_group, 1);
                    skin_geometry_batch_load(json_path);
                    skin_geometry_batch_finish();
                    s_remote_geometry_bytes += geometry_data_len;
                }
            }
        }
    }

    RemoteSkinSlot *slot = &s_remote_slots[s_remote_slot_count];
    zero(slot, sizeof(*slot));

    copy_text(slot->uuid_hex, uuid_hex, sizeof(slot->uuid_hex) - 1);
    copy_text(slot->registered_name, reg_name, sizeof(slot->registered_name) - 1);
    slot->content_hash = content_hash;
    slot->has_cape = cape_png_path[0] != '\0';
    if (cape_rgba_len) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_remote_skin_cape(reg_name, slot->has_cape ? "saved" : "save_failed"));
    }

    slot->skin_name_scratch = 0;
    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&slot->skin_name_str, slot->registered_name, &slot->skin_name_scratch);
    slot->display_name_scratch = 0;
    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&slot->display_name_str, slot->registered_name,
                                              &slot->display_name_scratch);
    reinterpret_cast<StrCtorFn>(SEAM_StrCtor)(&slot->wire_skin_id_str, skin_id ? skin_id : "Standard_Custom",
                                              &slot->display_name_scratch);

    png_path[0] = '\0';
    string_concat(png_path, sizeof(png_path), NUMC3DS_SKINS_DIR "/remote/");
    string_concat(png_path, sizeof(png_path), reg_name);
    string_concat(png_path, sizeof(png_path), ".png");

    zero(slot->texture_location, sizeof(slot->texture_location));
    reinterpret_cast<ResourceLocationCtorFn>(SEAM_ResourceLocation_ctor)(slot->texture_location, png_path, 1);

    const auto *local_skin = static_cast<const SkinNativeView *>(
        find_local_skin_by_id(skin_picker_get_repository(), skin_id));
    if (local_skin) {
        category = local_skin->category;
        outer_layer_geometry = local_skin->outer_layer_geometry;
        scale = local_skin->scale;
    } else if (geometry_name && geometry_name[0]) {
        category = skin_hash_geometry_name(geometry_name);
    } else {
        // PlayerList transmits the skin ID and pixels, Recover the slim model from the ID
        bool slim = skin_id && (streq(skin_id, SKIN_WIRE_CUSTOM_SLIM_ID) || streq(skin_id, "Standard_Alex"));
        category = slim ? 0xf28d5423u : 0xc0bfc9b3u;
    }
    if (slot->has_cape) {
        /* setSkinId builds the model's cape part from this key and the renderer only draws a cape when it is set */
        outer_layer_geometry = SKIN_CAPE_GEOMETRY_KEY;
    }

    reinterpret_cast<SkinCtorFn>(SEAM_Skin_ctor)(slot->native_skin, &slot->skin_name_str, &slot->display_name_str,
                                               category, slot->texture_location, 1, outer_layer_geometry, scale);

    slot->is_valid = 1;
    s_remote_slot_count++;

    copy_text(out_registered_name, slot->registered_name, out_capacity - 1);
    return 1;
}

void remote_skin_service_reset() {
    for (u32 i = 0; i < s_remote_slot_count; i++) {
        RemoteSkinSlot *slot = &s_remote_slots[i];
        if (slot->is_valid) {
            reinterpret_cast<SkinDtorFn>(SEAM_Skin_dtor)(slot->native_skin);
            if (slot->skin_name_str) {
                reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&slot->skin_name_str);
            }
            if (slot->display_name_str) {
                reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&slot->display_name_str);
            }
            if (slot->wire_skin_id_str) {
                reinterpret_cast<StrDtorFn>(SEAM_StrDtor)(&slot->wire_skin_id_str);
            }
            slot->is_valid = 0;
        }
    }
    if (s_remote_slots && s && s->host.heap_free) {
        s->host.heap_free(s_remote_slots);
    }
    s_remote_slots = nullptr;
    s_remote_slot_count = 0;
    s_local_cape_name[0] = '\0';
    s_local_cape_dirty = 0;
    s_local_cape_applied = 0;
    s_local_target = nullptr;
    s_remote_geometry_bytes = 0;
    wt_fs_delete_tree(NUMC3DS_SKINS_DIR "/remote");
}

static void *on_skin_repository_get_skin(void *repo, const NativeGstdString *skin_name) {
    SkinRepositoryGetSkinFn original = reinterpret_cast<SkinRepositoryGetSkinFn>(s_skin_repo_get_skin_hook.trampoline);
    const char *name_bytes = nullptr;
    u32 name_len = 0;
    void *skin = nullptr;
    if (!repo || !skin_name || !native_string_view(skin_name, &name_bytes, &name_len) || !name_bytes) {
        return fallback_skin_for_repo(repo);
    }
    skin = remote_skin_service_find(name_bytes, name_len);
    if (skin) {
        return skin;
    }
    skin = skin_service_find_dynamic_skin(skin_name);
    if (skin) {
        return skin;
    }

    skin = original(repo, skin_name);
    return skin ? skin : fallback_skin_for_repo(repo);
}

static void cape_texture_path(const char *registered_name, char *out, u32 capacity) {
    out[0] = '\0';
    string_concat(out, capacity, NUMC3DS_SKINS_DIR "/remote/");
    string_concat(out, capacity, registered_name);
    string_concat(out, capacity, "_cape.png");
}

static const RemoteSkinSlot *find_slot_by_name(const NativeGstdString *name) {
    const char *bytes = nullptr;
    u32 length = 0;
    if (!s_remote_slots || !native_string_view(name, &bytes, &length) || !bytes) {
        return nullptr;
    }
    for (u32 i = 0; i < s_remote_slot_count; i++) {
        const RemoteSkinSlot *slot = &s_remote_slots[i];
        if (slot->is_valid && text_len(slot->registered_name) == length &&
            compare_mem(slot->registered_name, bytes, length) == 0) {
            return slot;
        }
    }
    return nullptr;
}

static const RemoteSkinSlot *find_cape_slot(const char *name) {
    if (!s_remote_slots || !name) {
        return nullptr;
    }
    for (u32 i = 0; i < s_remote_slot_count; i++) {
        const RemoteSkinSlot *slot = &s_remote_slots[i];
        if (slot->is_valid && slot->has_cape && streq(slot->registered_name, name)) {
            return slot;
        }
    }
    return nullptr;
}

static int native_strings_equal(const NativeGstdString *a, const NativeGstdString *b) {
    const char *a_bytes = nullptr;
    const char *b_bytes = nullptr;
    u32 a_length = 0;
    u32 b_length = 0;
    if (a->handle == b->handle) {
        return 1; /* the usual case: resolveSkin shares one buffer between both names once they match */
    }
    int a_ok = native_string_view(a, &a_bytes, &a_length);
    int b_ok = native_string_view(b, &b_bytes, &b_length);
    if (!a_ok || !b_ok) {
        return a_ok == b_ok;
    }
    return a_length == b_length && compare_mem(a_bytes, b_bytes, a_length) == 0;
}

static void set_cape_texture(SkinInfoCapeView *info, const char *registered_name) {
    char cape_path[REMOTE_CAPE_PATH_MAX];
    const char *current = nullptr;
    u32 current_length = 0;
    cape_texture_path(registered_name, cape_path, sizeof(cape_path));
    if (!native_string_view(&info->cape_texture, &current, &current_length) ||
        current_length != text_len(cape_path) || compare_mem(current, cape_path, current_length)) {
        NativeGstdString path;
        native_string_construct(&path, cape_path);
        native_string_assign(&info->cape_texture, &path);
        native_string_release(&path);
    }
}

void remote_skin_service_set_local_cape(const char *registered_name) {
    if (registered_name) {
        copy_text(s_local_cape_name, registered_name, sizeof(s_local_cape_name) - 1);
    } else {
        s_local_cape_name[0] = '\0';
    }
    s_local_cape_dirty = 1;
    s_local_target = nullptr;
}

static SkinInfoCapeView *local_skin_info() {
    void *game = s ? s->host.minecraft_game : nullptr;
    void *client = game ? reinterpret_cast<GetObjectFn>(SEAM_MinecraftGame_getClientInstance)(game) : nullptr;
    void *level = client ? reinterpret_cast<GetObjectFn>(SEAM_ClientInstance_getLevel)(client) : nullptr;
    void *player = level ? reinterpret_cast<GetObjectFn>(SEAM_Level_getPrimaryLocalPlayer)(level) : nullptr;
    return player ? reinterpret_cast<SkinInfoCapeView *>(static_cast<u8 *>(player) + SEAM_Player_skinInfoOffset)
                  : nullptr;
}

/* the local SkinInfo after a skin change or a new self cape: give its model the cape part, or take ours off */
static void apply_local_cape(SkinInfoCapeView *info, int skin_changed) {
    if (s_local_cape_name[0] && find_cape_slot(s_local_cape_name)) {
        if (info->cape_geometry != SKIN_CAPE_GEOMETRY_KEY) {
            u32 category = info->category;
            info->category = 0; /* setSkinId returns early for an unchanged category */
            reinterpret_cast<SkinInfoSetSkinIdFn>(SEAM_SkinInfo_setSkinId)(info, category, SKIN_CAPE_GEOMETRY_KEY);
        }
        set_cape_texture(info, s_local_cape_name);
        s_local_cape_applied = 1;
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_skin_info_cape(s_local_cape_name, info->cape_geometry, 1));
    } else if (s_local_cape_applied) {
        s_local_cape_applied = 0;
        if (!skin_changed) {
            /* resolve the selected skin again next frame, so the model is exactly what the skin itself has (built-in
               cape skins keep their own capes) */
            NativeGstdString empty;
            native_string_construct(&empty, "");
            native_string_assign(&info->current_name, &empty);
            native_string_release(&empty);
            info->category = 0;
        }
    }
}

static void on_skin_info_resolve_skin(void *skin_info) {
    SkinInfoResolveSkinFn original = reinterpret_cast<SkinInfoResolveSkinFn>(s_skin_info_resolve_hook.trampoline);
    auto *info = static_cast<SkinInfoCapeView *>(skin_info);
    if (!info) {
        original(skin_info);
        return;
    }
    /* this runs every frame for every drawn player: only do work when the skin changes */
    int changed = !native_strings_equal(&info->wanted_name, &info->current_name);
    if (changed && (find_slot_by_name(&info->wanted_name) || find_slot_by_name(&info->current_name))) {
        /* remote skins often share a category (Steve/Alex): without this setSkinId keeps the old model, so a cape
           would stay after it was removed, or a new cape would have no cape part to draw on */
        info->category = 0;
    }
    original(skin_info);

    if (changed) {
        const RemoteSkinSlot *slot = find_slot_by_name(&info->current_name);
        if (slot && slot->has_cape) {
            int ready = info->cape_geometry == SKIN_CAPE_GEOMETRY_KEY;
            if (ready) {
                set_cape_texture(info, slot->registered_name);
            }
            DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                                  diagnostic_skin_info_cape(slot->registered_name, info->cape_geometry, ready));
        }
    }
    if (changed && (s_local_cape_name[0] || s_local_cape_applied)) {
        /* a skin change is rare: look the local player up fresh (it may have respawned into a new SkinInfo) */
        if (info == local_skin_info()) {
            s_local_cape_dirty = 0;
            s_local_target = nullptr;
            apply_local_cape(info, 1);
        }
    } else if (s_local_cape_dirty) {
        if (!s_local_target) {
            s_local_target = local_skin_info();
        }
        if (info == s_local_target) {
            s_local_cape_dirty = 0;
            s_local_target = nullptr;
            apply_local_cape(info, 0);
        }
    }
}

static void *on_skin_info_get_model(void *skin_info) {
    SkinInfoGetModelFn original = reinterpret_cast<SkinInfoGetModelFn>(s_skin_info_get_model_hook.trampoline);
    void *model = original(skin_info);
    if (!model && skin_info) {
        void *fallback = fallback_skin();
        if (!fallback) {
            return nullptr;
        }
        /* SkinInfo resolves its model separately from its texture and name */
        reinterpret_cast<void (*)(void *, u32, u32)>(SEAM_SkinInfo_setSkinId)(
            skin_info, static_cast<SkinNativeView *>(fallback)->category,
            static_cast<SkinNativeView *>(fallback)->outer_layer_geometry);
        model = static_cast<SkinInfoView *>(skin_info)->model;
    }
    return model;
}

int remote_skin_service_install_hook() {
    remote_skin_service_reset();

    zero(&s_skin_repo_get_skin_hook, sizeof(s_skin_repo_get_skin_hook));
    s_skin_repo_get_skin_hook.target = SEAM_SkinRepository_getSkin;
    s_skin_repo_get_skin_hook.replacement = reinterpret_cast<u32>(on_skin_repository_get_skin);
    s_skin_repo_get_skin_hook.expected[0] = 0xE92D4FF0u;
    s_skin_repo_get_skin_hook.expected[1] = 0xE24DD014u;
    if (s->host.install_hook(&s_skin_repo_get_skin_hook)) {
        return -90;
    }

    zero(&s_skin_info_get_model_hook, sizeof(s_skin_info_get_model_hook));
    s_skin_info_get_model_hook.target = SEAM_SkinInfo_getSkinModel;
    s_skin_info_get_model_hook.replacement = reinterpret_cast<u32>(on_skin_info_get_model);
    s_skin_info_get_model_hook.expected[0] = 0xE92D4010u;
    s_skin_info_get_model_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&s_skin_info_get_model_hook)) {
        return -91;
    }

    zero(&s_skin_info_resolve_hook, sizeof(s_skin_info_resolve_hook));
    s_skin_info_resolve_hook.target = SEAM_SkinInfo_resolveSkin;
    s_skin_info_resolve_hook.replacement = reinterpret_cast<u32>(on_skin_info_resolve_skin);
    s_skin_info_resolve_hook.expected[0] = 0xE92D4070u;
    s_skin_info_resolve_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&s_skin_info_resolve_hook)) {
        return -92;
    }

    return 0;
}
