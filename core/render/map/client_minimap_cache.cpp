#include "client_minimap_cache.h"
#include "../../item/map_saved_data_view.h"
#include "../../network/auth/crypto.h"
#include "../../world_transfer/world_transfer_fs.h"
#include <bit>

static_assert(std::endian::native == std::endian::little);
inline constexpr char cache_root[] = "sdmc:/Minecraft 3DS/ServerMaps";
inline constexpr u32 pixel_bytes = 128 * 128 * sizeof(u32);

struct MapCacheHeader {
    u32 magic;
    u32 version;
    s32 x;
    s32 z;
    s32 dimension;
    u32 scale;
    u8 checksum[32];
};
static_assert(sizeof(MapCacheHeader) == 56);
static_assert(offsetof(MapCacheHeader, checksum) == 24);
constinit static ClientMinimapCacheKey current{};

static void checksum(const void *bytes, u32 count, u8 digest[32]) {
    Sha256Context hash;
    sha256_init(&hash);
    sha256_update(&hash, bytes, count);
    sha256_final(&hash, digest);
}

void client_minimap_cache_select(const char *server, u16 port, const char *world, u32 world_length, u32 seed) {
    current = {};
    if (!server || !*server || !port || (!world && world_length)) {
        return;
    }
    Sha256Context hash;
    sha256_init(&hash);
    sha256_update(&hash, server, text_len(server) + 1);
    sha256_update(&hash, &port, sizeof(port));
    sha256_update(&hash, &seed, sizeof(seed));
    if (world_length) {
        sha256_update(&hash, world, world_length);
    }
    sha256_final(&hash, current.digest);
    current.valid = wt_fs_mount_sdmc() && wt_fs_mkdirs(cache_root);
}

ClientMinimapCacheKey client_minimap_cache_current() {
    return current;
}

static void cache_path(char path[128], const ClientMinimapCacheKey &key, const MapSavedDataView *map) {
    Sha256Context hash;
    sha256_init(&hash);
    sha256_update(&hash, key.digest, sizeof(key.digest));
    const s32 coordinates[] = {map->dimension, map->center_x, map->center_z};
    sha256_update(&hash, coordinates, sizeof(coordinates));
    u8 digest[32];
    sha256_final(&hash, digest);
    copy_text(path, cache_root, 127);
    unsigned length = text_len(path);
    path[length++] = '/';
    constexpr char hex[] = "0123456789abcdef";
    for (u8 byte : digest) {
        path[length++] = hex[byte >> 4];
        path[length++] = hex[byte & 15];
    }
    copy_text(path + length, ".map", 127 - length);
}

bool client_minimap_cache_load(const ClientMinimapCacheKey &key, MapSavedDataView *map) {
    if (!key.valid || !map || !map->pixels) {
        return false;
    }
    char path[128];
    cache_path(path, key, map);
    WtFsFile file{};
    if (!wt_fs_open_file(path, 0, &file)) {
        return false;
    }
    MapCacheHeader header;
    long long size = 0;
    u32 read = 0;
    bool valid = wt_fs_get_file_size(&file, &size) && size == sizeof(header) + pixel_bytes &&
                 wt_fs_read(&file, 0, &header, sizeof(header), &read) && read == sizeof(header) &&
                 header.magic == 0x50414D4Eu && header.version == 1 && header.x == map->center_x &&
                 header.z == map->center_z && header.dimension == map->dimension && header.scale == map->scale;
    if (valid) {
        valid = wt_fs_read(&file, sizeof(header), map->pixels, pixel_bytes, &read) && read == pixel_bytes;
        u8 digest[32];
        if (valid) {
            checksum(map->pixels, pixel_bytes, digest);
            valid = bytes_equal(header.checksum, digest, sizeof(digest));
        }
        if (!valid) {
            zero(map->pixels, pixel_bytes);
        }
    }
    wt_fs_close_file(&file);
    return valid;
}

bool client_minimap_cache_save(const ClientMinimapCacheKey &key, const MapSavedDataView *map) {
    if (!key.valid || !map || !map->pixels) {
        return false;
    }
    char path[128];
    cache_path(path, key, map);
    MapCacheHeader header{0x50414D4Eu, 1, map->center_x, map->center_z, map->dimension, map->scale, {}};
    checksum(map->pixels, pixel_bytes, header.checksum);
    if (!wt_fs_file_exists(path) && !wt_fs_create_file(path, sizeof(header) + pixel_bytes)) {
        return false;
    }
    WtFsFile file{};
    if (!wt_fs_open_file(path, 1, &file)) {
        return false;
    }
    u32 written = 0;
    bool result = wt_fs_write_unflushed(&file, sizeof(header), map->pixels, pixel_bytes, &written) &&
                  written == pixel_bytes && wt_fs_write_unflushed(&file, 0, &header, sizeof(header), &written) &&
                  written == sizeof(header) && wt_fs_flush(&file);
    wt_fs_close_file(&file);
    return result;
}
