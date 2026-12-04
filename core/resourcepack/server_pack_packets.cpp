#include "server_pack_packets.h"

#include "server_pack_keys.h"
#include "../state.h"
#include "../util/string_util.h"
#include "../network/session/connection_progress.h"
#include "../ui/framework/ui_localize.h"
#include "resource_pack_packet_views.h"
#include "../network/network_views.h"

enum {
    PACKET_SENDER_VTBL_SEND_BROADCAST = 2,
};

struct NativePackInfo {
    NativeGstdString uuid;
    NativeGstdString version;
    u64 size;
};

static_assert(sizeof(NativePackInfo) == 16, "Native pack offer stride");
static_assert(sizeof(ServerPackNativeId) == 8, "Native stack entry stride");
static_assert(sizeof(ServerPackNativeVector) == 12, "Native vector layout");

static void string_init(void *value, const char *text) {
    u32 allocator = 0;
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(value, text, &allocator);
}

int server_pack_packets_text(const NativeGstdString *value, char *text, u32 capacity) {
    const char *bytes;
    u32 length;
    if (!text || !capacity || !native_string_view(value, &bytes, &length) || !length || length >= capacity) {
        return 0;
    }
    for (u32 index = 0; index < length; index++) {
        if (!bytes[index]) {
            return 0;
        }
    }
    cp(text, bytes, length);
    text[length] = 0;
    return 1;
}

static int read_offers(const ServerPackNativeVector *vector, int behavior, ServerPackOffer *offers, u32 *count) {
    u32 begin = reinterpret_cast<u32>(vector->begin);
    u32 end = reinterpret_cast<u32>(vector->end);
    const NativePackInfo *entry = static_cast<const NativePackInfo *>(vector->begin);
    if (end < begin || (end - begin) % sizeof(*entry)) {
        return 0;
    }
    u32 amount = (end - begin) / sizeof(*entry);
    if (amount > SERVER_PACK_LIMIT - *count) {
        return 0;
    }
    for (u32 index = 0; index < amount; index++) {
        ServerPackOffer *offer = &offers[*count];
        if (!server_pack_packets_text(&entry[index].uuid, offer->uuid, sizeof(offer->uuid)) ||
            !server_pack_packets_text(&entry[index].version, offer->version, sizeof(offer->version)) ||
            !entry[index].size || entry[index].size > 0x7FFFFFFFu) {
            return 0;
        }
        offer->size = static_cast<u32>(entry[index].size);
        offer->behavior = behavior;
        (*count)++;
    }
    return 1;
}

static bool merge_shared_pack_offers(ServerPackOffer *offers, u32 *count) {
    u32 unique = 0;
    for (u32 index = 0; index < *count; index++) {
        const ServerPackOffer &offer = offers[index];
        u32 match = 0;
        while (match < unique && !streq(offers[match].uuid, offer.uuid)) {
            match++;
        }
        if (match == unique) {
            offers[unique++] = offer;
            continue;
        }
        // a pack can occur in both stacks, but both offers must describe the same download
        ServerPackOffer &existing = offers[match];
        if (!streq(existing.version, offer.version) || existing.size != offer.size ||
            existing.key_length != offer.key_length || !bytes_equal(existing.content_key, offer.content_key,
                                                                  offer.key_length)) {
            return false;
        }
        existing.behavior |= offer.behavior;
    }
    *count = unique;
    return true;
}

int server_pack_packets_offers(const void *packet, ServerPackOffer *offers, u32 *count, int *required) {
    if (!packet || !offers || !count || !required) {
        return 0;
    }
    *count = 0;
    const ResourcePacksInfoPacketView *info = static_cast<const ResourcePacksInfoPacketView *>(packet);
    *required = info->required != 0;
    return read_offers(&info->behavior_packs, 1, offers, count) &&
           read_offers(&info->resource_packs, 0, offers, count) && server_pack_keys_apply(offers, *count) &&
           merge_shared_pack_offers(offers, count);
}

static void *create_packet(u32 id) {
    void *packet = nullptr;
    reinterpret_cast<void (*)(void **, u32)>(SEAM_MinecraftPackets_createPacket)(&packet, id);
    return packet;
}

void server_pack_packets_release(void *packet) {
    if (packet) {
        reinterpret_cast<void (*)(void *)>((*static_cast<void ***>(packet))[NATIVE_VTBL_DELETE])(packet);
    }
}

static int send_packet(void *handler, void *packet) {
    void *sender = handler ? static_cast<ClientNetworkHandlerView *>(handler)->packet_sender : nullptr;
    int success = sender && packet && *static_cast<void ***>(sender) &&
                  (*static_cast<void ***>(sender))[PACKET_SENDER_VTBL_SEND_BROADCAST];
    if (success) {
        reinterpret_cast<void (*)(void *, void *)>((*static_cast<void ***>(sender))[PACKET_SENDER_VTBL_SEND_BROADCAST])(
            sender, packet);
    }
    server_pack_packets_release(packet);
    return success;
}

int server_pack_packets_response(void *handler, u8 status, const ServerPackOffer *offers, u32 count) {
    NativeGstdString *strings;
    if (count > SERVER_PACK_LIMIT || (count && !offers)) {
        return 0;
    }
    void *packet = create_packet(8);
    if (!packet) {
        return 0;
    }
    static_cast<ResourcePackClientResponsePacketView *>(packet)->status = status;
    ServerPackNativeVector *ids = &static_cast<ResourcePackClientResponsePacketView *>(packet)->pack_ids;
    if (count) {
        strings = static_cast<NativeGstdString *>(
            reinterpret_cast<void *(*)(u32, void *)>(SEAM_gstd_allocator_allocate)(count * sizeof(*strings), nullptr));
        if (!strings) {
            server_pack_packets_release(packet);
            return 0;
        }
        ids->begin = strings;
        ids->end = strings;
        ids->capacity = strings + count;
        for (u32 index = 0; index < count; index++) {
            string_init(&strings[index], offers[index].uuid);
            ids->end = strings + index + 1;
        }
    }
    return send_packet(handler, packet);
}

int server_pack_packets_request(void *handler, const char *uuid, u32 index) {
    NativeGstdString id;
    void *packet = create_packet(0x55);
    if (!packet) {
        return 0;
    }
    string_init(&id, uuid);
    ResourcePackChunkRequestPacketView *request = static_cast<ResourcePackChunkRequestPacketView *>(packet);
    reinterpret_cast<void (*)(void *, void *)>(SEAM_StrAssign)(&request->pack_id, &id);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&id);
    request->chunk_index = index;
    return send_packet(handler, packet);
}

static int copy_ids(ServerPackNativeVector *destination, const ServerPackNativeVector *source) {
    u32 begin = reinterpret_cast<u32>(source->begin);
    u32 end = reinterpret_cast<u32>(source->end);
    const ServerPackNativeId *original = static_cast<const ServerPackNativeId *>(source->begin);
    if (end < begin || (end - begin) % sizeof(*original)) {
        return 0;
    }
    u32 count = (end - begin) / sizeof(*original);
    if (count > SERVER_PACK_LIMIT) {
        return 0;
    }
    if (!count) {
        return 1;
    }
    ServerPackNativeId *entries;
    entries = static_cast<ServerPackNativeId *>(
        reinterpret_cast<void *(*)(u32, void *)>(SEAM_gstd_allocator_allocate)(count * sizeof(*entries), nullptr));
    if (!entries) {
        return 0;
    }
    destination->begin = entries;
    destination->end = entries;
    destination->capacity = entries + count;
    for (u32 index = 0; index < count; index++) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(&entries[index].uuid,
                                                                                    &original[index].uuid);
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_gstd_string_copyCtor)(&entries[index].version,
                                                                                    &original[index].version);
        destination->end = entries + index + 1;
    }
    return 1;
}

void *server_pack_packets_copy_stack(const void *source) {
    void *packet = create_packet(7);
    if (!packet) {
        return nullptr;
    }
    ResourcePackStackPacketView *copy = static_cast<ResourcePackStackPacketView *>(packet);
    const ResourcePackStackPacketView *original = static_cast<const ResourcePackStackPacketView *>(source);
    copy->required = original->required;
    if (!copy_ids(&copy->behavior_packs, &original->behavior_packs) ||
        !copy_ids(&copy->resource_packs, &original->resource_packs)) {
        server_pack_packets_release(packet);
        return nullptr;
    }
    return packet;
}

void server_pack_packets_fail(void *handler) {
    void *client = handler ? static_cast<ClientNetworkHandlerView *>(handler)->client : nullptr;
    NativeGstdString empty;
    NativeGstdString message;
    if (!client) {
        return;
    }
    void *chooser = reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getScreenChooser)(client);
    string_init(&empty, "");
    ui_localized_string("disconnectionScreen.resourcePack", nullptr, &message.handle);
    connection_progress_fail();
    reinterpret_cast<void (*)(void *, void *, void *, void *)>(SEAM_ScreenChooser_setDisconnectScreen)(
        chooser, &empty, &message, &empty);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&message);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&empty);
}
