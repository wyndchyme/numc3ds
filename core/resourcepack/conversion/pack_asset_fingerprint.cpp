#include "pack_asset_fingerprint.h"

#include "../server_pack_resources.h"
#include "../../commands/native_types.h"
#include "../../network/auth/crypto.h"
#include "../../state.h"
#include "numc3ds_resource_content.h"

enum {
    PACK_ADAPTER_DELEGATE = 32,
};

static int rom_root(void *pack, const char **root, u32 *length, u32 depth) {
    if (!pack || depth == 16 || !*static_cast<void ***>(pack) ||
        reinterpret_cast<u32>((*static_cast<void ***>(pack))[5]) != SEAM_ResourcePack_hasResource ||
        !native_string_view(static_cast<const NativeGstdString *>(static_cast<void *>(static_cast<u8 *>(pack) + 8)),
                            root, length)) {
        return 0;
    }
    const char *p = *root;
    u32 n = *length;
    if (n >= 5 && !__builtin_memcmp(p, "rom:/", 5)) {
        p += 5;
        n -= 5;
    } else if (n >= 6 && !__builtin_memcmp(p, "rom2:/", 6)) {
        p += 6;
        n -= 6;
    }
    if (n < 14 || __builtin_memcmp(p, "resourcepacks/", 14)) {
        return 0;
    }
    void *delegate = *reinterpret_cast<void **>(static_cast<u8 *>(pack) + PACK_ADAPTER_DELEGATE);
    if (delegate) {
        const char *other;
        u32 size;
        if (!rom_root(delegate, &other, &size, depth + 1)) {
            return 0;
        }
    }
    return 1;
}

int pack_asset_fingerprint(const PackAssetLayer *layer, const char *path, u8 digest[32]) {
    if (layer->read == server_pack_resources_read) {
        return server_pack_resources_content_digest(layer->context, path, digest);
    }
#ifdef NUMC3DS_ROM_ATLAS_CONTENT_ID
    static const char content[] = "NuMC3DS-ROM-atlas-1:" NUMC3DS_ROM_ATLAS_CONTENT_ID;
    const char *root = "";
    u32 length = 0;
    if (layer->read == pack_asset_read_native) {
        if (!rom_root(layer->context, &root, &length, 0)) {
            return -2;
        }
        NativeGstdString name;
        u32 scratch = 0;
        reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&name, path, &scratch);
        int present = reinterpret_cast<int (*)(void *, void *)>(SEAM_ResourcePack_hasResource)(layer->context, &name);
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&name);
        if (!present) {
            return 0;
        }
    } else if (layer->read == pack_asset_read_native_cache) {
        static const char paths[] = NUMC3DS_ROM_GEOMETRY_PATHS;
        const char *at = paths;
        while (*at && !streq(at, path)) {
            at += text_len(at) + 1;
        }
        if (!*at) {
            return 0;
        }
    } else {
        return -2;
    }
    /* ROM inputs are immutable for this build, their build-time artifact
       identity covers atlas metadata, referenced textures and base geometry */
    Sha256Context sha;
    sha256_init(&sha);
    sha256_update(&sha, content, sizeof(content));
    sha256_update(&sha, &length, sizeof(length));
    sha256_update(&sha, root, length);
    sha256_update(&sha, path, text_len(path) + 1);
    sha256_final(&sha, digest);
    return 1;
#else
    return -2;
#endif
}
