#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_manifest.h"
#include "pack_json.h"
#include "../pack_catalogue.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../util/string_util.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"

static int version_string(void *value, char *text, u32 capacity) {
    return pack_version_parse(value, text, capacity);
}

static int manifest_failure(const char *reason, const char *uuid) {
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_manifest_manifest_failed(reason, uuid));
    return 0;
}

int pack_manifest_convert(const char *directory, const char *uuid, const char *version) {
    char path[WT_FS_MAX_PATH];
    char manifest_version[64];
    NativeJsonValue root;
    const char *failure = "write";
    int success = 0;
    if (!wt_fs_join(path, sizeof(path), directory, "manifest.json") || !pack_json_read(path, &root)) {
        if (!wt_fs_join(path, sizeof(path), directory, "pack_manifest.json") || !pack_json_read(path, &root)) {
            return manifest_failure("read", uuid);
        }
    }
    void *header;
    header = pack_json_member(&root, "header");
    const char *manifest_uuid;
    manifest_uuid = pack_json_string(pack_json_member(header, "uuid"));
    if (!manifest_uuid) {
        manifest_uuid = pack_json_string(pack_json_member(header, "pack_id"));
    }
    PackIdentity header_identity;
    {
        if (!manifest_uuid || !pack_identity_parse(header, &header_identity) || !streq(header_identity.uuid, uuid)) {
            failure = "uuid";
            goto cleanup;
        }
        if (!version_string(pack_json_member(header, "version"), manifest_version, sizeof(manifest_version)) &&
            !version_string(pack_json_member(header, "packs_version"), manifest_version, sizeof(manifest_version))) {
            failure = "header_version";
            goto cleanup;
        }
        if (!streq(manifest_version, version)) {
            failure = "version_mismatch";
            goto cleanup;
        }
        void *modules = pack_json_member(&root, "modules");
        if (!pack_json_size(modules)) {
            modules = pack_json_member(header, "modules");
        }
        if (!pack_json_size(modules)) {
            failure = "modules";
            goto cleanup;
        }
        /* the native repository expects module versions as strings in the manifest header, preserve the source
           manifest and its remaining fields */
        for (u32 index = 0; index < pack_json_size(modules); index++) {
            void *module = pack_json_index(modules, index);
            char module_version[64];
            PackIdentity module_identity;
            if (!module ||
                !version_string(pack_json_member(module, "version"), module_version, sizeof(module_version)) ||
                !pack_identity_parse(module, &module_identity) ||
                !pack_json_set_string(module, "uuid", module_identity.uuid) ||
                !pack_json_set_string(module, "version", module_version)) {
                failure = "module_version";
                goto cleanup;
            }
        }
        void *dependencies = pack_json_member(&root, "dependencies");
        if (!pack_json_size(dependencies)) {
            dependencies = pack_json_member(header, "dependencies");
        }
        for (u32 index = 0; index < pack_json_size(dependencies); index++) {
            void *dependency = pack_json_index(dependencies, index);
            PackIdentity identity;
            if (!pack_identity_parse(dependency, &identity) ||
                !pack_json_set_string(dependency, "uuid", identity.uuid) ||
                !pack_json_set_string(dependency, "version", identity.version)) {
                failure = "dependency";
                goto cleanup;
            }
            if (!pack_json_string(pack_json_member(dependency, "type")) &&
                !pack_json_set_string(dependency, "type", "resources")) {
                goto cleanup;
            }
        }
        if (pack_json_size(dependencies) && !pack_json_copy_member(header, "dependencies", dependencies)) {
            goto cleanup;
        }
        if (!pack_json_set_string(header, "pack_id", uuid) || !pack_json_set_string(header, "packs_version", version) ||
            !pack_json_copy_member(header, "modules", modules) ||
            !wt_fs_join(path, sizeof(path), directory, "pack_manifest.json")) {
            failure = "native_header";
            goto cleanup;
        }
        success = pack_json_write(path, &root);
    }
cleanup:
    pack_json_release(&root);
    if (!success) {
        return manifest_failure(failure, uuid);
    }
    return success;
}
