#include "player_list_native.h"
#include "../../../diagnostics/network/protocol_trace.h"
#include "../../seams.h"
#include "host_packet_writers.h"
#include "../../resourcepack/host_pack_archives.h"
#include "../../resourcepack/host_pack_peer.h"
#include "../../resourcepack/server_pack_packets.h"
#include "../../resourcepack/host_pack_upload.h"
#include "../../hook_manager.h"
#include "../../skin/skin_wire.h"
#include "../../skin/skin_picker_hooks.h"
#include "../../commands/native_types.h"
#include "../../resourcepack/world_pack_service.h"
#include "../../../diagnostics/network_debug.h"

struct PackInfoEntryView {
    NativeGstdString uuid;
    NativeGstdString version;
    u64 size;
};
static_assert(offsetof(PackInfoEntryView, version) == 4, "PackInfoEntryView.version");
static_assert(offsetof(PackInfoEntryView, size) == 8, "PackInfoEntryView.size");
static_assert(sizeof(PackInfoEntryView) == 16, "PackInfoEntryView stride");

struct PackInfoPacketView {
    u8 reserved00[8];
    u8 required;
    u8 reserved09[3];
    PackInfoEntryView *behavior_begin;
    PackInfoEntryView *behavior_end;
    PackInfoEntryView *behavior_capacity;
    PackInfoEntryView *resources_begin;
    PackInfoEntryView *resources_end;
};
static_assert(offsetof(PackInfoPacketView, required) == 8, "PackInfoPacketView.required");
static_assert(offsetof(PackInfoPacketView, resources_begin) == 24, "PackInfoPacketView.resources_begin");
static_assert(offsetof(PackInfoPacketView, resources_end) == 28, "PackInfoPacketView.resources_end");
static_assert(offsetof(PackInfoPacketView, behavior_begin) == 12, "PackInfoPacketView.behavior_begin");
static_assert(offsetof(PackInfoPacketView, behavior_end) == 16, "PackInfoPacketView.behavior_end");
static_assert(sizeof(PackInfoPacketView) == 32, "PackInfoPacketView prefix");

struct PlayerListPacketView {
    u8 reserved00[8];
    NativePlayerListEntry *begin;
    NativePlayerListEntry *end;
    NativePlayerListEntry *capacity;
    u8 action;
};
static_assert(offsetof(PlayerListPacketView, begin) == 8, "PlayerListPacketView.begin");
static_assert(offsetof(PlayerListPacketView, end) == 12, "PlayerListPacketView.end");
static_assert(offsetof(PlayerListPacketView, action) == 20, "PlayerListPacketView.action");
static_assert(sizeof(PlayerListPacketView) == 24, "PlayerListPacketView prefix");

constinit static NuMC3DS_Hook player_list_hook{};
constinit static NuMC3DS_Hook pack_info_hook{};

static void write_blob(void *stream, const u8 *bytes, u32 length) {
    NativeGstdString value = {};
    u32 *base = reinterpret_cast<u32 *(*)(u32, u32, u32)>(SEAM_gstd_string_allocate)(0, length, length);
    if (!base) {
        reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeUnsignedVarInt)(stream, 0);
        return;
    }
    value.handle = reinterpret_cast<u32>(base + 3);
    cp(reinterpret_cast<void *>(value.handle), bytes, length);
    reinterpret_cast<u8 *>(value.handle)[length] = 0;
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeString)(stream, &value);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&value);
}

static void on_player_list_write(void *packet, void *stream) {
    NativePlayerListEntry *entry = static_cast<PlayerListPacketView *>(packet)->begin;
    NativePlayerListEntry *end = static_cast<PlayerListPacketView *>(packet)->end;
    u8 action = static_cast<PlayerListPacketView *>(packet)->action;
    void *repository = skin_picker_get_repository();
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeByte)(stream, action);
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeUnsignedVarInt)(
        stream,
        static_cast<u32>(reinterpret_cast<const u8 *>(end) - reinterpret_cast<const u8 *>(entry)) / sizeof(*entry));
    for (; entry != end; entry++) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeUuid)(stream, entry->uuid);
        if (action == 0u) {
            SkinWireAsset asset;
            NativeGstdString skin_id = {};
            u32 scratch = 0;
            void *skin = repository ? reinterpret_cast<void *(*)(void *, const void *)>(SEAM_SkinRepository_getSkin)(
                                          repository, &entry->skin_id)
                                    : nullptr;
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeEntityUniqueId)(stream, entry);
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeString)(stream, &entry->name);
            if (skin_wire_build_for_skin(skin, &asset)) {
                reinterpret_cast<void (*)(void *, const char *, u32 *)>(SEAM_StrCtor)(&skin_id, asset.skin_id,
                                                                                      &scratch);
                reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeString)(stream, &skin_id);
                write_blob(stream, asset.bytes, asset.length);
                reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&skin_id);
                skin_wire_release(&asset);
            } else {
                reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeString)(stream,
                                                                                                &entry->skin_id);
                reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeUnsignedVarInt)(stream, 0);
                DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_host_packet_writers_roster_skin_unavailable());
            }
        }
    }
}

static int contains_pack(const PackInfoEntryView *begin, const PackInfoEntryView *end, const HostPackArchive *archive) {
    for (const PackInfoEntryView *entry = begin; entry != end; entry++) {
        char uuid[64], version[64];
        if (server_pack_packets_text(&entry->uuid, uuid, sizeof(uuid)) &&
            server_pack_packets_text(&entry->version, version, sizeof(version)) &&
            streq(uuid, archive->identity.uuid) && streq(version, archive->identity.version)) {
            return 1;
        }
    }
    return 0;
}

static void write_pack_entry(void *stream, const void *uuid, const void *version, u64 size) {
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeString)(stream, uuid);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeString)(stream, version);
    reinterpret_cast<void (*)(void *, u64)>(SEAM_BinaryStream_writeUnsignedInt64)(stream, size);
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeUnsignedVarInt)(stream, 0);
}

static void write_pack_list(void *stream, const PackInfoEntryView *begin, const PackInfoEntryView *end, int behavior) {
    u32 count = (reinterpret_cast<u32>(end) - reinterpret_cast<u32>(begin)) / sizeof(*begin);
    u32 selected = host_pack_archives_count();
    HostPackFormat format = host_pack_peer_format();
    for (u32 i = 0; i < selected; i++) {
        if (host_pack_archives_get(i)->behavior == behavior && !contains_pack(begin, end, host_pack_archives_get(i))) {
            count++;
        }
    }
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeUnsignedInt)(stream, count);
    for (const PackInfoEntryView *entry = begin; entry != end; entry++) {
        char uuid[64], version[64];
        const HostPackArchive *archive = nullptr;
        if (server_pack_packets_text(&entry->uuid, uuid, sizeof(uuid)) &&
            server_pack_packets_text(&entry->version, version, sizeof(version))) {
            archive = host_pack_archives_find(uuid, version);
        }
        write_pack_entry(stream, &entry->uuid, &entry->version,
                         archive ? host_pack_archives_offer_size(archive, format) : entry->size);
    }
    for (u32 i = 0; i < selected; i++) {
        const HostPackArchive *archive = host_pack_archives_get(i);
        if (archive->behavior != behavior || contains_pack(begin, end, archive)) {
            continue;
        }
        NativeGstdString uuid, version;
        u32 allocator = 0;
        reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&uuid, archive->identity.uuid,
                                                                               &allocator);
        reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&version, archive->identity.version,
                                                                               &allocator);
        write_pack_entry(stream, &uuid, &version, host_pack_archives_offer_size(archive, format));
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&version);
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&uuid);
    }
}

static void on_pack_info_write(void *packet, void *stream) {
    if (world_pack_service_has_stack()) {
        static_cast<PackInfoPacketView *>(packet)->required = world_pack_service_required() != 0;
    }
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeByte)(
        stream, static_cast<PackInfoPacketView *>(packet)->required);
    write_pack_list(stream, static_cast<PackInfoPacketView *>(packet)->behavior_begin,
                    static_cast<PackInfoPacketView *>(packet)->behavior_end, 1);
    write_pack_list(stream, static_cast<PackInfoPacketView *>(packet)->resources_begin,
                    static_cast<PackInfoPacketView *>(packet)->resources_end, 0);
}

int host_packet_writers_install() {
    if (host_pack_upload_install()) {
        return -123;
    }
    if (hook_install_pair(&player_list_hook, SEAM_PlayerListPacket_write, on_player_list_write, 0xE92D4070u,
                          0xE1A06001u)) {
        return -121;
    }
    return hook_install_pair(&pack_info_hook, SEAM_ResourcePacksInfoPacket_write, on_pack_info_write, 0xE92D41F0u,
                             0xE1A05000u)
               ? -122
               : 0;
}
