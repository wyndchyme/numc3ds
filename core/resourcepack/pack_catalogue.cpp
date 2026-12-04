#include "../util/texture_3dst_format.h"
#include "../../diagnostics/timing.h"
#include "../../diagnostics/resourcepack/service_trace.h"
#include "pack_catalogue.h"
#include "resource_pack_service.h"
#include "resource_pack_discovery.h"
#include "server_pack_resources.h"
#include "conversion/pack_asset_reader.h"
#include "conversion/pack_json.h"
#include "../state.h"
#include "../commands/native_types.h"
#include "../../diagnostics/network_debug.h"
#include "../util/native_json.h"
#include "pack_view.h"
#include "behavior_pack_service.h"
#include "builtin_pack_sizes.h"

constinit static PackCatalogueEntry *entries{};
constinit static u32 count{};
constinit static void *repository{};
constinit static PackCatalogueEntry *builtin_metadata{};
constinit static u32 metadata_reads{}, metadata_hits{};
static_assert(sizeof(builtin_pack_bytes) / sizeof(builtin_pack_bytes[0]) == PACK_BUILTIN_THEME_COUNT);
static const char *const builtin_folders[] = {"vanilla/client", "candy",   "cartoon", "city",    "fantasy",
                                              "mario",          "plastic", "natural", "festive", "steampunk"};
static const char *const builtin_labels[] = {"vanilla", "candy",   "cartoon", "city",    "fantasy",
                                             "mario",   "plastic", "natural", "festive", "steampunk"};
static_assert(sizeof(builtin_labels) / sizeof(builtin_labels[0]) == PACK_BUILTIN_THEME_COUNT, "built-in theme count");

u32 pack_manifest_module_types(void *manifest) {
    void *modules = pack_json_member(manifest, "modules");
    if (!pack_json_size(modules)) {
        modules = pack_json_member(pack_json_member(manifest, "header"), "modules");
    }
    u32 types = 0;
    for (u32 i = 0; i < pack_json_size(modules); i++) {
        const char *type = pack_json_string(pack_json_member(pack_json_index(modules, i), "type"));
        if (type && streq(type, "resources")) {
            types |= PACK_MODULE_RESOURCES;
        } else if (type && streq(type, "data")) {
            types |= PACK_MODULE_DATA;
        }
    }
    return types;
}

int pack_version_parse(void *value, char *out, u32 capacity) {
    const char *string = pack_json_string(value);
    u32 parts[3];
    u32 used = 0;
    if (!string && pack_json_size(value) != 3) {
        return 0;
    }
    for (u32 index = 0; index < 3; index++) {
        if (string) {
            u64 number = 0;
            u32 digits = 0;
            while (*string >= '0' && *string <= '9') {
                number = number * 10 + *string++ - '0';
                if (number > 0xFFFFFFFFULL) {
                    return 0;
                }
                digits++;
            }
            if (!digits || (index < 2 ? *string != '.' : *string != 0)) {
                return 0;
            }
            parts[index] = number;
            if (index < 2) {
                string++;
            }
        } else {
            void *part = pack_json_index(value, index);
            if (!part || (!native_json_value_is_int(part) && !native_json_value_is_uint(part))) {
                return 0;
            }
            s64 integer = native_json_value_as_int64(part);
            if (integer < 0 || integer > 0xFFFFFFFFLL) {
                return 0;
            }
            parts[index] = integer;
        }
    }
    for (u32 index = 0; index < 3; index++) {
        char digits[11];
        u32 n = 0;
        u32 number = parts[index];
        do {
            digits[n++] = '0' + number % 10;
            number /= 10;
        } while (number);
        if (used + n + (index != 0) >= capacity) {
            return 0;
        }
        if (index) {
            out[used++] = '.';
        }
        while (n) {
            out[used++] = digits[--n];
        }
    }
    out[used] = 0;
    return 1;
}

int pack_identity_parse(void *object, PackIdentity *identity) {
    const char *uuid = pack_json_string(pack_json_member(object, "uuid"));
    if (!uuid) {
        uuid = pack_json_string(pack_json_member(object, "pack_id"));
    }
    if (!uuid || text_len(uuid) != 36 || !wt_fs_copy_text(identity->uuid, sizeof(identity->uuid), uuid)) {
        return 0;
    }
    for (u32 i = 0; i < 36; i++) {
        char c = identity->uuid[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') {
                return 0;
            }
        } else if (c >= 'A' && c <= 'F') {
            identity->uuid[i] += 'a' - 'A';
        } else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return 0;
        }
    }
    return pack_version_parse(pack_json_member(object, "version"), identity->version, sizeof(identity->version)) ||
           pack_version_parse(pack_json_member(object, "packs_version"), identity->version, sizeof(identity->version));
}

static int builtin_index(const char *path) {
    for (u32 i = 0; i < sizeof(builtin_folders) / sizeof(builtin_folders[0]); i++) {
        char suffix[64];
        wt_fs_join(suffix, sizeof(suffix), "resourcepacks", builtin_folders[i]);
        u32 a = text_len(path);
        u32 b = text_len(suffix);
        if (a && path[a - 1] == '/') {
            a--;
        }
        if (a >= b && !__builtin_memcmp(path + a - b, suffix, b)) {
            return i;
        }
    }
    return -1;
}

static int append_pack(void *pack) {
    u8 *bytes = nullptr;
    u32 length = 0;
    if (!pack) {
        return 0;
    }
    for (u32 i = 0; i < count; i++) {
        if (entries[i].pack == pack) {
            return 1;
        }
    }
    const PackView *native = static_cast<const PackView *>(pack);
    const char *native_path = native->path;
    int builtin = native_path && native->builtin_location ? builtin_index(native_path) : -1;
    if (builtin >= 0 && builtin_metadata && builtin_metadata[builtin].pack == pack &&
        streq(builtin_metadata[builtin].directory, native_path)) {
        const PackCatalogueEntry *cached = &builtin_metadata[builtin];
        metadata_hits++;
        for (u32 i = 0; i < count; i++) {
            if (streq(entries[i].identity.uuid, cached->identity.uuid) &&
                streq(entries[i].identity.version, cached->identity.version)) {
                return 1;
            }
        }
        if (count == PACK_CATALOGUE_LIMIT) {
            return 0;
        }
        entries[count++] = *cached;
        return 1;
    }
    metadata_reads++;
    int read = pack_asset_read_native(pack, "manifest.json", &bytes, &length);
    if (read != 1) {
        read = pack_asset_read_native(pack, "pack_manifest.json", &bytes, &length);
    }
    if (read != 1) {
        return 1;
    }
    NativeJsonValue root;
    int parsed = pack_json_parse(bytes, length, &root);
    s->host.heap_free(bytes);
    if (!parsed) {
        return 1;
    }
    void *header = pack_json_member(&root, "header");
    u32 modules = pack_manifest_module_types(&root);
    PackIdentity identity;
    if (modules && pack_identity_parse(header, &identity)) {
        const char *path = static_cast<const PackView *>(pack)->path;
        const char *name = pack_json_string(pack_json_member(header, "name"));
        const char *description = pack_json_string(pack_json_member(header, "description"));
        if (!path) {
            goto done;
        }
        u32 slot = count;
        for (u32 i = 0; i < count; i++) {
            if (!streq(entries[i].identity.uuid, identity.uuid) ||
                !streq(entries[i].identity.version, identity.version)) {
                continue;
            }
            if (builtin_index(path) >= 0 || *(static_cast<u8 *>(pack) + 17) != 1) {
                goto done;
            }
            slot = i;
            break;
        }
        if (slot == PACK_CATALOGUE_LIMIT) {
            pack_json_release(&root);
            return 0;
        }
        PackCatalogueEntry *entry = &entries[slot];
        zero(entry, sizeof(*entry));
        entry->identity = identity;
        if (!wt_fs_copy_text(entry->directory, sizeof(entry->directory), path)) {
            goto done;
        }
        wt_fs_copy_text(entry->name, sizeof(entry->name), name ? name : entry->identity.uuid);
        wt_fs_copy_text(entry->description, sizeof(entry->description), description ? description : "");
        entry->pack = pack;
        entry->modules = modules;
        cp(&entry->bytes, static_cast<u8 *>(pack) + 24, sizeof(entry->bytes));
        server_pack_resources_size(pack, &entry->bytes);
        entry->builtin_index = builtin_index(path);
        entry->base = entry->builtin_index == 0;
        entry->external = server_pack_resources_contains(pack);
        if (!entry->external && (modules & PACK_MODULE_DATA)) {
            entry->base = 1;
        }
        if (entry->builtin_index >= 0) {
            unsigned used = 0;
            append(entry->name, sizeof(entry->name), &used, "resourcePack.");
            append(entry->name, sizeof(entry->name), &used, builtin_labels[entry->builtin_index]);
            append(entry->name, sizeof(entry->name), &used, ".name");
            used = 0;
            append(entry->description, sizeof(entry->description), &used, "resourcePack.");
            append(entry->description, sizeof(entry->description), &used, builtin_labels[entry->builtin_index]);
            append(entry->description, sizeof(entry->description), &used, ".description");
        }
        wt_fs_join(entry->icon, sizeof(entry->icon), path, "pack_icon.png");
        if (entry->builtin_index >= 0) {
            entry->bytes = builtin_pack_bytes[entry->builtin_index];
            char folder[64];
            wt_fs_join(folder, sizeof(folder), "resourcepacks", builtin_folders[entry->builtin_index]);
            wt_fs_join(entry->icon, sizeof(entry->icon), folder, "pack_icon.png");
        }
        entry->icon_width = entry->icon_height = 64;
        u8 *icon = nullptr;
        u32 icon_bytes = 0;
        if (pack_asset_read_native(pack, "pack_icon.3dst", &icon, &icon_bytes) == 1) {
            if (icon_bytes >= sizeof(Texture3dstHeader)) {
                Texture3dstHeader header = texture_3dst_read_header(icon);
                if (header.magic == TEXTURE_3DST_MAGIC && header.version == TEXTURE_3DST_VERSION && header.width &&
                    header.height && header.width <= 512 && header.height <= 512) {
                    entry->icon_width = header.width;
                    entry->icon_height = header.height;
                }
            }
            s->host.heap_free(icon);
        }
        if (slot == count) {
            count++;
        }
        /* Built-in metadata is immutable for the running release, external
           packs keep their normal refresh path after imports or changes */
        if (builtin >= 0) {
            if (!builtin_metadata) {
                builtin_metadata =
                    static_cast<PackCatalogueEntry *>(s->host.heap_alloc(sizeof(*builtin_metadata) * 10));
                if (builtin_metadata) {
                    zero(builtin_metadata, sizeof(*builtin_metadata) * 10);
                }
            }
            if (builtin_metadata) {
                builtin_metadata[builtin] = *entry;
            }
        }
    }
done:
    pack_json_release(&root);
    return 1;
}

int pack_catalogue_refresh(void *game) {
    if (!game) {
        return 0;
    }
    repository = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackRepository)(game);
    if (!repository) {
        return 0;
    }
    u32 started = diagnostic_clock_milliseconds();
    metadata_reads = metadata_hits = 0;
    resource_pack_service_register_custom_packs(repository);
    behavior_pack_service_discover(repository);
    if (!entries) {
        entries = static_cast<PackCatalogueEntry *>(s->host.heap_alloc(PACK_CATALOGUE_LIMIT * sizeof(*entries)));
    }
    if (!entries) {
        return 0;
    }
    count = 0;
    for (u32 offset = 4; offset <= 16; offset += 12) {
        void ***vector = reinterpret_cast<void ***>(static_cast<u8 *>(repository) + offset);
        if (reinterpret_cast<u32>(vector[1]) < reinterpret_cast<u32>(vector[0]) ||
            reinterpret_cast<u32>(vector[1]) - reinterpret_cast<u32>(vector[0]) > 4096) {
            return 0;
        }
        for (void **p = vector[0]; p != vector[1]; p++) {
            if (!append_pack(*p)) {
                return 0;
            }
        }
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_catalogue_catalogue_timing(
                                            metadata_reads, metadata_hits, diagnostic_clock_milliseconds() - started));
    return count != 0;
}

u32 pack_catalogue_count() {
    return count;
}
const PackCatalogueEntry *pack_catalogue_get(u32 index) {
    return index < count ? &entries[index] : nullptr;
}
const PackCatalogueEntry *pack_catalogue_pack(void *pack) {
    for (u32 i = 0; i < count; i++) {
        if (entries[i].pack == pack) {
            return &entries[i];
        }
    }
    if (!pack) {
        return nullptr;
    }
    const u8 *manifest = reinterpret_cast<const u8 *(*)(void *)>(SEAM_ResourcePack_getManifest)(pack);
    const char *uuid, *version;
    u32 a, b;
    if (!native_string_view(reinterpret_cast<const NativeGstdString *>(manifest + 4), &uuid, &a) ||
        !native_string_view(reinterpret_cast<const NativeGstdString *>(manifest + 12), &version, &b)) {
        return nullptr;
    }
    for (u32 i = 0; i < count; i++) {
        if (streq(entries[i].identity.uuid, uuid) && streq(entries[i].identity.version, version)) {
            return &entries[i];
        }
    }
    return nullptr;
}
const PackCatalogueEntry *pack_catalogue_find(const PackIdentity *identity) {
    for (u32 i = 0; i < count; i++) {
        if (entries[i].external && *(static_cast<u8 *>(entries[i].pack) + 17) == 1 &&
            streq(entries[i].identity.uuid, identity->uuid) && streq(entries[i].identity.version, identity->version)) {
            return &entries[i];
        }
    }
    /* Prefer the newest matching installed registration otherwise */
    for (u32 i = count; i; i--) {
        if (streq(entries[i - 1].identity.uuid, identity->uuid) &&
            streq(entries[i - 1].identity.version, identity->version)) {
            return &entries[i - 1];
        }
    }
    return nullptr;
}
const PackCatalogueEntry *pack_catalogue_builtin(int index) {
    for (u32 i = 0; i < count; i++) {
        if (entries[i].builtin_index == index) {
            return &entries[i];
        }
    }
    return nullptr;
}
u32 pack_catalogue_builtin_theme(int index) {
    if (index < 0 || static_cast<u32>(index) >= sizeof(builtin_labels) / sizeof(builtin_labels[0])) {
        index = 0;
    }
    return resource_pack_joaat_hash(index ? builtin_labels[index] : "minecraft");
}
void *pack_catalogue_repository() {
    return repository;
}
