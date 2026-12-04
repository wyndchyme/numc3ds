#include "../../item/map_saved_data_view.h"
#include "network/protocol/native_packet_views.h"
#include "network/network_views.h"
#include "map_compat.h"
#include "map_packet_identity.h"
#include "../../render/map/map_update_batch.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"

using LevelDoesMapExistFn = int (*)(void *, int, u32, u32);
using LevelGetMapSavedDataFn = void *(*)(void *, int, u32, u32);
using LevelCreateMapSavedDataFn = void *(*)(void *, const u32 *);
using MapPacketApplyFn = void (*)(void *, void *);

struct MapPacketView {
    void *packet;
    u32 *ids;
    u32 *ids_end;
    u32 flags;
    u8 first_scale;
};

constinit static NuMC3DS_Hook map_read_hook{};
constinit static NuMC3DS_Hook map_write_hook{};
constinit static NuMC3DS_Hook map_handler_hook{};

static void *map_data_for_id(void *level, const u32 *id, int create) {
    if (!level || !id) {
        return nullptr;
    }
    if (reinterpret_cast<LevelDoesMapExistFn>(SEAM_Level_doesMapExist)(level, 0, id[0], id[1])) {
        return (reinterpret_cast<LevelGetMapSavedDataFn>(SEAM_Level_getMapSavedData))(level, 0, id[0], id[1]);
    }
    return create ? reinterpret_cast<LevelCreateMapSavedDataFn>(SEAM_Level_createMapSavedData)(level, id) : nullptr;
}

static int map_id_vector(void *packet, u32 **begin_out, u32 **end_out) {
    if (!packet || !begin_out || !end_out) {
        return 0;
    }
    u32 *begin = static_cast<NativeMapDataPacketView *>(packet)->ids_begin;
    u32 *end = static_cast<NativeMapDataPacketView *>(packet)->ids_end;
    if (!begin || !end || reinterpret_cast<u32>(end) <= reinterpret_cast<u32>(begin)) {
        return 0;
    }
    u32 bytes = reinterpret_cast<u32>(end) - reinterpret_cast<u32>(begin);
    if ((bytes & 7u) != 0u || bytes > 256u) {
        return 0;
    }
    *begin_out = begin;
    *end_out = end;
    return 1;
}

static int map_packet_decode(void *packet, MapPacketView *view) {
    if (!view || !map_id_vector(packet, &view->ids, &view->ids_end)) {
        return 0;
    }
    view->packet = packet;
    view->flags = static_cast<NativeMapDataPacketView *>(packet)->flags;
    view->first_scale = static_cast<NativeMapDataPacketView *>(packet)->scale;
    return 1;
}

static void on_map_packet(void *handler, void *, void *packet) {
    MapPacketView view;

    if (!handler || !map_packet_decode(packet, &view)) {
        return;
    }

    void *level;
    level = static_cast<ClientNetworkHandlerView *>(handler)->level;
    if (!level || !reinterpret_cast<int (*)(void *)>(SEAM_Level_isClientSide)(level)) {
        return;
    }

    void *main_data = nullptr;
    void *previous_data = nullptr;
    u8 scale = view.first_scale;
    const u32 *main_id = view.ids;

    if ((view.flags & 8u) != 0u) {
        for (const u32 *id = view.ids; id < view.ids_end; id += 2) {
            void *data = map_data_for_id(level, id, 1);
            if (!data) {
                return;
            }
            if (!main_data) {
                main_data = data;
            }
            static_cast<MapSavedDataView *>(data)->scale = scale++;
            if (previous_data) {
                static_cast<MapSavedDataView *>(previous_data)->tracked_id[0] = id[0];
                static_cast<MapSavedDataView *>(previous_data)->tracked_id[1] = id[1];
            }
            previous_data = data;
        }
        if (previous_data) {
            static_cast<MapSavedDataView *>(previous_data)->tracked_id[0] = 0xFFFFFFFFu;
            static_cast<MapSavedDataView *>(previous_data)->tracked_id[1] = 0xFFFFFFFFu;
        }
    } else {
        main_data = map_data_for_id(level, main_id, 0);
    }

    if (!main_data) {
        return;
    }
    if ((view.flags & (2u | 4u)) != 0u) {
        reinterpret_cast<MapPacketApplyFn>(SEAM_MapItemDataPacket_applyToMap)(packet, main_data);
    }
    static_cast<MapSavedDataView *>(main_data)->dirty = 1;
    map_update_batch_notify(main_data);
}

/* entry r4 is MapItemDataPacket, protocol 113 has no fields at +20/+24
   clear them and resume past their reads */
[[gnu::naked]] static void on_map_read_skip_extra_ints() {
    __asm__ volatile(
        "mov r0, #0\n"
        "str r0, [r4, #20]\n"
        "str r0, [r4, #24]\n"
        "ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItemDataPacket_read_skipExtraIntsResume) "\n");
}

/* entry is MapItemDataPacket::write before the fields at +20/+24
   protocol 113 has no such fields, resume past their writes */
[[gnu::naked]] static void on_map_write_skip_extra_ints() {
    __asm__ volatile("ldr pc, =" NUMC3DS_SEAM_ASM(SEAM_MapItemDataPacket_write_skipExtraIntsResume) "\n");
}

int map_compat_install() {
    zero(&map_read_hook, sizeof(map_read_hook));
    map_read_hook.target = SEAM_MapItemDataPacket_read_extraIntsHook;
    map_read_hook.replacement = reinterpret_cast<u32>(on_map_read_skip_extra_ints);
    map_read_hook.expected[0] = 0xE59D0048u;
    map_read_hook.expected[1] = 0xEBFD8037u;
    int result = s->host.install_hook(&map_read_hook);
    if (result) {
        return result;
    }

    zero(&map_write_hook, sizeof(map_write_hook));
    map_write_hook.target = SEAM_MapItemDataPacket_write_extraIntsHook;
    map_write_hook.replacement = reinterpret_cast<u32>(on_map_write_skip_extra_ints);
    map_write_hook.expected[0] = 0xE5941014u;
    map_write_hook.expected[1] = 0xE1A0000Bu;
    result = s->host.install_hook(&map_write_hook);
    if (result) {
        return result;
    }

    zero(&map_handler_hook, sizeof(map_handler_hook));
    map_handler_hook.target = SEAM_ClientNetworkHandler_handleMapItemDataPacket;
    map_handler_hook.replacement = reinterpret_cast<u32>(on_map_packet);
    map_handler_hook.expected[0] = 0xE92D4FF7u;
    map_handler_hook.expected[1] = 0xE1A05000u;
    result = s->host.install_hook(&map_handler_hook);
    return result ? result : map_packet_identity_install();
}
