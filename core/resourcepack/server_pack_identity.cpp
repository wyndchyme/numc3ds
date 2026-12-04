#include "server_pack_identity.h"
#include "conversion/pack_asset_reader.h"
#include "download/pack_cache.h"
#include "server_pack_resources.h"
#include "../network/auth/crypto.h"
#include "../commands/native_types.h"
#include "../state.h"
#include "numc3ds_resource_content.h"
#include "pack_storage_cache.h"

int server_pack_identity(const PackAssetLayer *layers, const char *const *geometry, u32 count,
                         const char *base_geometry, u8 key[32]) {
#ifdef NUMC3DS_RESOURCE_CONTENT_ID
    static const char content[] = "NuMC3DS-USA-v9408-fingerprint-1:" NUMC3DS_RESOURCE_CONTENT_ID;
    Sha256Context digest;
    sha256_init(&digest);
    sha256_update(&digest, content, sizeof(content));
    sha256_update(&digest, &count, sizeof(count));
    for (u32 index = 0; index < count; index++) {
        const char *root;
        u32 length;
        if (!layers[index].context ||
            !native_string_view(reinterpret_cast<NativeGstdString *>(static_cast<u8 *>(layers[index].context) + 8),
                                &root, &length) ||
            !length) {
            return 0;
        }
        if (layers[index].read == server_pack_resources_read) {
            u8 local_digest[32];
            if (server_pack_resources_prepared_digest(layers[index].context, local_digest)) {
                sha256_update(&digest, local_digest, sizeof(local_digest));
            } else {
                char directory[PACK_CACHE_PATH_BYTES];
                char name[65];
                const char *entry = pack_storage_cache_entry(PACK_STORAGE_DOWNLOADS, root);
                u32 root_length = entry ? static_cast<u32>(entry - root) : 0;
                if (!entry ||
                    (length != root_length + 64 && !(length == root_length + 65 && root[length - 1] == '/'))) {
                    return 0;
                }
                cp(name, root + root_length, 64);
                name[64] = 0;
                cp(directory, root, root_length + 64);
                directory[root_length + 64] = 0;
                if (!pack_cache_ready_directory(directory, name)) {
                    return 0;
                }
            }
        } else if (layers[index].read != pack_asset_read_native ||
                   !(text_starts_with(root, "rom:/") || text_starts_with(root, "rom2:/") || text_starts_with(root, "resourcepacks/"))) {
            /* mutable SD packs require their normal content fingerprint */
            return 0;
        }
        sha256_update(&digest, &length, sizeof(length));
        sha256_update(&digest, root, length);
        length = text_len(geometry[index]);
        sha256_update(&digest, &length, sizeof(length));
        sha256_update(&digest, geometry[index], length);
    }
    u32 length = text_len(base_geometry);
    sha256_update(&digest, &length, sizeof(length));
    sha256_update(&digest, base_geometry, length);
    sha256_final(&digest, key);
    return 1;
#else
    return 0;
#endif
}
