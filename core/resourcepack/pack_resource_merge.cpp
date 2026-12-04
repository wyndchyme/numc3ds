#include "pack_resource_merge.h"
#include "pack_extensions.h"
#include "world_pack_selection.h"
#include "server_pack_resources.h"
#include "conversion/pack_asset_reader.h"
#include "conversion/pack_json.h"
#include "../state.h"
#include "../util/native_json.h"
#include "resource_pack_manager_view.h"

static int merge_flipbooks(void *destination, void *source) {
    for (u32 i = 0; i < pack_json_size(source); i++) {
        void *entry = pack_json_index(source, i);
        const char *name = pack_json_string(pack_json_member(entry, "atlas_tile"));
        if (!name) {
            return 0;
        }
        u32 j;
        for (j = 0; j < pack_json_size(destination); j++) {
            const char *prior = pack_json_string(pack_json_member(pack_json_index(destination, j), "atlas_tile"));
            if (prior && streq(prior, name)) {
                break;
            }
        }
        if (j == pack_json_size(destination)) {
            native_json_value_append(destination, entry);
        }
    }
    return 1;
}

int pack_resource_merge_read(const char *resource, void *output) {
    void *manager = pack_extensions_manager();
    int animation = resource && streq(resource, "textures/flipbook_textures.json");
    if (!manager || !resource || (!animation && !streq(resource, "blocks.json"))) {
        return 0;
    }
    NativeJsonValue merged;
    if (!pack_json_parse(reinterpret_cast<const u8 *>(animation ? "[]" : "{}"), 2, &merged)) {
        return -1;
    }
    void *seen[256];
    u32 seen_count = 0;
    int success = 1;
    for (u32 category = 0; success && category < RESOURCE_PACK_STACK_COUNT; category++) {
        const WorldPackStackEntry *entries;
        u32 count = world_pack_stack_entries(resource_pack_manager_view(manager)->stacks[category], &entries);
        for (u32 i = 0; success && i < count; i++) {
            void *pack = entries[i].pack;
            u32 j;
            for (j = 0; j < seen_count; j++) {
                if (seen[j] == pack) {
                    break;
                }
            }
            if (j < seen_count) {
                continue;
            }
            if (seen_count == sizeof(seen) / sizeof(seen[0])) {
                success = 0;
                break;
            }
            seen[seen_count++] = pack;
            u8 *bytes = nullptr;
            u32 length;
            int read = server_pack_resources_contains(pack)
                           ? server_pack_resources_read(pack, resource, &bytes, &length)
                           : pack_asset_read_native(pack, resource, &bytes, &length);
            if (read < 0) {
                success = 0;
                break;
            }
            if (read == 1) {
                NativeJsonValue layer;
                success = pack_json_parse(bytes, length, &layer);
                if (success) {
                    success = animation ? merge_flipbooks(&merged, &layer) : pack_json_merge_defaults(&merged, &layer);
                    pack_json_release(&layer);
                }
            }
            if (bytes) {
                s->host.heap_free(bytes);
            }
        }
    }
    if (success) {
        NativeGstdString text = {};
        native_json_value_write_string(&text, &merged);
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(output, &text);
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&text);
    }
    pack_json_release(&merged);
    return success ? 1 : -1;
}
