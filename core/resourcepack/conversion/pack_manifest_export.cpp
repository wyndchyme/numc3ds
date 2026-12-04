#include "pack_manifest_export.h"
#include "pack_json.h"
#include "pack_binary_json.h"
#include "../pack_catalogue.h"
#include "../../util/native_json.h"

static int version_array(void *object, const char *member, const char *version) {
    char text[80] = "[";
    if (!append_text_checked(text, sizeof(text), version) || !append_text_checked(text, sizeof(text), "]")) {
        return 0;
    }
    for (char *at = text; *at; at++) {
        if (*at == '.') {
            *at = ',';
        }
    }
    NativeJsonValue array;
    if (!pack_json_parse(reinterpret_cast<const u8 *>(text), text_len(text), &array)) {
        return 0;
    }
    int result = pack_json_copy_member(object, member, &array);
    pack_json_release(&array);
    return result;
}

static int read_manifest(const char *directory, NativeJsonValue *root) {
    static const char *const names[] = {"manifest.json", "pack_manifest.json", "pack_manifest.bjson"};
    char path[WT_FS_MAX_PATH];
    for (u32 i = 0; i < sizeof(names) / sizeof(*names); i++) {
        if (!wt_fs_join(path, sizeof(path), directory, names[i])) {
            return 0;
        }
        if (wt_fs_file_exists(path)) {
            return i == 2 ? pack_binary_json_read(path, root) : pack_json_read(path, root);
        }
    }
    return 0;
}

int pack_manifest_export(const char *directory, const PackExportStream *stream, u32 *size) {
    NativeJsonValue source = {}, root = {};
    static const char shape[] = "{\"format_version\":1,\"header\":{},\"modules\":[]}";
    int success = 0;
    {
        if (!read_manifest(directory, &source) ||
            !pack_json_parse(reinterpret_cast<const u8 *>(shape), sizeof(shape) - 1, &root)) {
            goto complete;
        }
        void *original = pack_json_member(&source, "header");
        void *header = pack_json_member(&root, "header");
        PackIdentity identity;
        if (!pack_identity_parse(original, &identity) || !pack_json_set_string(header, "uuid", identity.uuid) ||
            !version_array(header, "version", identity.version)) {
            goto complete;
        }
        static const char *const labels[] = {"name", "description"};
        for (u32 i = 0; i < sizeof(labels) / sizeof(*labels); i++) {
            const char *text = pack_json_string(pack_json_member(original, labels[i]));
            if (!pack_json_set_string(header, labels[i], text ? text : identity.uuid)) {
                goto complete;
            }
        }
        void *modules = pack_json_member(&source, "modules");
        if (!pack_json_size(modules)) {
            modules = pack_json_member(original, "modules");
        }
        if (!pack_json_size(modules)) {
            goto complete;
        }
        void *out_modules = pack_json_member(&root, "modules");
        for (u32 i = 0; i < pack_json_size(modules); i++) {
            void *module = pack_json_index(modules, i);
            PackIdentity module_id;
            const char *type = pack_json_string(pack_json_member(module, "type"));
            if (!type || (!streq(type, "resources") && !streq(type, "data")) ||
                !pack_identity_parse(module, &module_id)) {
                goto complete;
            }
            NativeJsonValue value;
            if (!pack_json_parse(reinterpret_cast<const u8 *>("{}"), 2, &value)) {
                goto complete;
            }
            int valid = pack_json_set_string(&value, "type", type) &&
                        pack_json_set_string(&value, "uuid", module_id.uuid) &&
                        version_array(&value, "version", module_id.version);
            const char *description = pack_json_string(pack_json_member(module, "description"));
            if (valid && description) {
                valid = pack_json_set_string(&value, "description", description);
            }
            if (valid) {
                native_json_value_append(out_modules, &value);
            }
            pack_json_release(&value);
            if (!valid) {
                goto complete;
            }
        }
        void *dependencies = pack_json_member(&source, "dependencies");
        if (!pack_json_size(dependencies)) {
            dependencies = pack_json_member(original, "dependencies");
        }
        if (pack_json_size(dependencies)) {
            NativeJsonValue array;
            if (!pack_json_parse(reinterpret_cast<const u8 *>("[]"), 2, &array)) {
                goto complete;
            }
            int valid = 1;
            for (u32 i = 0; valid && i < pack_json_size(dependencies); i++) {
                PackIdentity dependency;
                NativeJsonValue value;
                if (!pack_identity_parse(pack_json_index(dependencies, i), &dependency) ||
                    !pack_json_parse(reinterpret_cast<const u8 *>("{}"), 2, &value)) {
                    valid = 0;
                    break;
                }
                valid = pack_json_set_string(&value, "uuid", dependency.uuid) &&
                        version_array(&value, "version", dependency.version);
                if (valid) {
                    native_json_value_append(&array, &value);
                }
                pack_json_release(&value);
            }
            valid = valid && pack_json_copy_member(&root, "dependencies", &array);
            pack_json_release(&array);
            if (!valid) {
                goto complete;
            }
        }
        success = pack_json_export(&root, stream, size);
    }
complete:
    pack_json_release(&root);
    pack_json_release(&source);
    return success;
}
