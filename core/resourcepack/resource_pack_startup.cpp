#include <atomic>
#include "../../diagnostics/timing.h"
#include "../../diagnostics/resourcepack/service_trace.h"
#include "resource_pack_startup.h"
#include "ui/framework/ui_pack_colors.h"
#include "resource_pack_service.h"
#include "server_pack_resources.h"
#include "pack_catalogue.h"
#include "world_pack_activation.h"
#include "world_pack_service.h"
#include "conversion/pack_input_cache.h"
#include "conversion/pack_native_prepare.h"
#include "pack_work.h"
#include "pack_native_sources.h"
#include "../util/console_model.h"
#include "../state.h"
#include "../../diagnostics/network_debug.h"

constinit static void *prepared_game{};
constinit static void *source_game{};
constinit static PackWork source_work{};
constinit static u32 source_started{};
constinit static int source_result{};
constinit static std::atomic_flag source_wait_lock{};

struct PreparedSource {
    PreparedSource *next;
    PackNativeSource *source;
};

constinit static PreparedSource *prepared_sources{};


static int prepare_sources(void *) {
    int result = 1;
    u32 retained = 0;
    const u32 limit = console_is_old3ds() ? 256 * 1024 : 2 * 1024 * 1024;
    for (int index = 0; index < resource_pack_service_get_count(); index++) {
        const CustomResourcePackEntry *entry = resource_pack_service_get_entry(index);
        if (!entry || !entry->is_valid) {
            continue;
        }
        PackNativeSource *source = pack_native_sources_prepare(entry->path, entry->uuid, entry->version);
        if (!source) {
            result = -1;
            continue;
        }
        const u32 bytes = sizeof(PreparedSource) + pack_native_sources_memory(source);
        auto *prepared = bytes <= limit - retained
                             ? static_cast<PreparedSource *>(s->host.heap_alloc(sizeof(PreparedSource)))
                             : nullptr;
        if (prepared) {
            *prepared = {prepared_sources, source};
            prepared_sources = prepared;
            retained += bytes;
        } else {
            pack_native_sources_release(source);
        }
    }
    return result;
}

void resource_pack_startup_begin(void *game) {
    if (!game || prepared_game == game || source_game == game || source_work.task) {
        return;
    }
    if (!resource_pack_service_discover_custom_packs()) {
        return;
    }
    source_game = game;
    source_started = diagnostic_clock_milliseconds();
    pack_input_cache_begin();
    /* only file outputs are prepared here, pack bindings, repository/catalogue
       state and native atlas selection remain on the resource-loading thread */
    source_result = pack_work_poll(&source_work, prepare_sources, nullptr);
}

void resource_pack_startup_wait_sources() {
    while (std::atomic_flag_test_and_set_explicit(&source_wait_lock, std::memory_order_acquire)) {
        pack_work_sleep();
    }
    if (source_work.task) {
        source_result = pack_work_wait(&source_work);
    }
    while (prepared_sources) {
        PreparedSource *prepared = prepared_sources;
        prepared_sources = prepared->next;
        pack_native_sources_publish(prepared->source);
        s->host.heap_free(prepared);
    }
    std::atomic_flag_clear_explicit(&source_wait_lock, std::memory_order_release);
}

void resource_pack_startup_prepare(void *game) {
    if (!game || prepared_game == game) {
        return;
    }
    void *repository = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackRepository)(game);
    if (!repository) {
        return;
    }
    prepared_game = game;
    u32 started = diagnostic_clock_milliseconds();
    pack_input_cache_begin();
    if (source_game == game) {
        resource_pack_startup_wait_sources();
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_resource_pack_startup_startup_sources_joined(
                                                source_result, diagnostic_clock_milliseconds() - started,
                                                diagnostic_clock_milliseconds() - source_started));
    }
    resource_pack_service_register_custom_packs(repository);
    u32 prepared = 0;
    u32 failed = 0;
    for (int index = 0; index < resource_pack_service_get_count(); index++) {
        CustomResourcePackEntry *entry = resource_pack_service_get_entry(index);
        if (!entry || !entry->pack_instance) {
            failed++;
            continue;
        }
        if (server_pack_resources_prepare_native(entry->pack_instance)) {
            prepared++;
        } else {
            failed++;
        }
    }
    if (pack_catalogue_refresh(game)) {
        WorldPackSelection *selection = static_cast<WorldPackSelection *>(s->host.heap_alloc(sizeof(*selection)));
        if (!selection) {
            failed++;
        } else {
            for (int index = 0; index < resource_pack_service_get_count(); index++) {
                CustomResourcePackEntry *entry = resource_pack_service_get_entry(index);
                const PackCatalogueEntry *pack = entry ? pack_catalogue_pack(entry->pack_instance) : nullptr;
                if (!pack) {
                    failed++;
                    continue;
                }
                zero(selection, sizeof(*selection));
                selection->count = 1;
                selection->packs[0] = pack->identity;
                if (!world_pack_activation_prepare(game, selection)) {
                    failed++;
                }
            }
            s->host.heap_free(selection);
        }
        if (!world_pack_service_preload(game)) {
            failed++;
        }
    } else {
        failed++;
    }
    ui_pack_colors_reload(reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getResourcePackManager)(game));
    pack_input_cache_end();
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_resource_pack_startup_startup_prepared(
                                            prepared, failed, diagnostic_clock_milliseconds() - started));
}
