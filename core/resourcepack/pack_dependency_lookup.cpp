#include "pack_dependency_lookup.h"
#include "../state.h"
#include "../commands/native_types.h"

constinit static NuMC3DS_Hook lookup_hook{};

static void *lookup(void *repository, const NativeGstdString *identity) {
    void *pack = reinterpret_cast<void *(*)(void *, const void *)>(lookup_hook.trampoline)(repository, identity);
    if (pack || !repository || !identity) {
        return pack;
    }
    const char *uuid, *version;
    u32 uuid_length, version_length;
    if (!native_string_view(identity, &uuid, &uuid_length) ||
        !native_string_view(identity + 1, &version, &version_length)) {
        return nullptr;
    }
    /* Reference-implementation dependencies name packs, but the native repository names modules, keep its module
       lookup, then resolve the converted pack identity */
    for (u32 offset = 4; offset <= 16; offset += 12) {
        void ***vector = reinterpret_cast<void ***>(static_cast<u8 *>(repository) + offset);
        for (void **entry = vector[0]; entry != vector[1]; entry++) {
            const u8 *manifest = reinterpret_cast<const u8 *(*)(void *)>(SEAM_ResourcePack_getManifest)(*entry);
            const char *pack_uuid, *pack_version;
            u32 a, b;
            /* MC3DS 1.9.19 identity accessors read the manifest's strings at +4 and +12 */
            if (native_string_view(reinterpret_cast<const NativeGstdString *>(manifest + 4), &pack_uuid, &a) &&
                native_string_view(reinterpret_cast<const NativeGstdString *>(manifest + 12), &pack_version, &b) &&
                a == uuid_length && b == version_length && streq(pack_uuid, uuid) && streq(pack_version, version)) {
                return *entry;
            }
        }
    }
    return nullptr;
}

int pack_dependency_lookup_install() {
    lookup_hook.target = SEAM_ResourcePackRepository_getResourcePackContainingModule;
    lookup_hook.replacement = reinterpret_cast<u32>(lookup);
    lookup_hook.expected[0] = 0xE92D41F0u;
    lookup_hook.expected[1] = 0xE1A06001u;
    return s->host.install_hook(&lookup_hook);
}
