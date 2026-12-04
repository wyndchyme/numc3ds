#include "application_trace.h"
#include "../../core/resourcepack/world_pack_selection.h"
#include "../../core/resourcepack/resource_pack_manager_view.h"
#include "../../core/resourcepack/server_pack_resources.h"

void diagnostic_pack_application_stage(const char *scope, const char *stage, const char *path, int result) {
    if (net_log_open(NET_LOG_INFO, "pack_application", stage)) {
        net_log_text("scope", scope);
        net_log_text("path", path ? path : "");
        net_log_signed("result", result);
        net_log_close();
    }
}

void diagnostic_pack_definition_stack(void *manager) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    const WorldPackStackEntry *entries;
    u32 count = world_pack_stack_entries(resource_pack_manager_view(manager)->merged_stack, &entries);
    for (u32 index = 0; index < count; index++) {
        void *pack = entries[index].pack;
        const char *directory = server_pack_resources_directory(pack);
        if (!directory) {
            const auto *path = reinterpret_cast<const NativeGstdString *>(static_cast<const u8 *>(pack) + 8);
            u32 length;
            native_string_view(path, &directory, &length);
        }
        if (net_log_open(NET_LOG_INFO, "pack_application", "definition_source")) {
            net_log_dec("index", index);
            net_log_text("directory", directory ? directory : "");
            net_log_close();
        }
    }
}

void diagnostic_pack_application_selection(const char *scope, const char *path, const WorldPackSelection *selection,
                                           int result) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    if (net_log_open(NET_LOG_INFO, "pack_application", "selection")) {
        net_log_text("scope", scope);
        net_log_text("path", path ? path : "");
        net_log_signed("result", result);
        net_log_dec("count", selection ? selection->count : 0);
        net_log_flag("required", selection && selection->required);
        net_log_close();
    }
    if (!selection || selection->count > PACK_CATALOGUE_LIMIT) {
        return;
    }
    for (u32 i = 0; i < selection->count; i++) {
        const PackIdentity *identity = &selection->packs[i];
        const PackCatalogueEntry *entry = pack_catalogue_find(identity);
        if (net_log_open(NET_LOG_INFO, "pack_application", "pack")) {
            net_log_text("scope", scope);
            net_log_dec("index", i);
            net_log_text("uuid", identity->uuid);
            net_log_text("version", identity->version);
            net_log_flag("resolved", entry != nullptr);
            if (entry) {
                net_log_text("directory", entry->directory);
                net_log_dec("modules", entry->modules);
            }
            net_log_close();
        }
    }
}
