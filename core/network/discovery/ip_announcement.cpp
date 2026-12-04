#include <3ds.h>
#include "../network_views.h"
#include <atomic>
#include "../../../diagnostics/network/discovery_trace.h"
#include "../../seams.h"
#include "ip_announcement.h"
#include "../protocol/byte_order.h"
#include "discovery.h"
#include "../raknet/offline_magic.h"
#include "../session/ip_host_service.h"
#include "../../commands/native_types.h"
#include "../../hook_manager.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"

struct LocalServerLocatorView {
    u8 reserved00[8];
    u64 guid;
};

static_assert(offsetof(LocalServerLocatorView, guid) == 8, "LocalServerLocatorView.guid");
static_assert(sizeof(LocalServerLocatorView) == 16, "LocalServerLocatorView prefix");

struct AnnouncementState {
    char name[DISCOVERY_FIELD_BYTES];
    char world[DISCOVERY_FIELD_BYTES];
    u32 current_players;
    u32 maximum_players;
    u32 game_type;
    u64 guid;
};

constinit static AnnouncementState announcement{};
constinit static std::atomic_flag announcement_lock{};
constinit static std::atomic<u8> announcing{};
constinit static NuMC3DS_Hook announce_hook{};
constinit static NuMC3DS_Hook stop_hook{};

static u32 copy_gstd(char *destination, u32 capacity, const NativeGstdString *source) {
    if (!capacity) {
        return 0;
    }
    if (!source || !source->handle) {
        destination[0] = 0;
        return 0;
    }
    u32 length = *reinterpret_cast<const u32 *>(source->handle - 4u);
    if (length >= capacity) {
        length = capacity - 1u;
    }
    for (u32 index = 0; index < length; index++) {
        destination[index] = reinterpret_cast<const char *>(source->handle)[index];
    }
    destination[length] = 0;
    return length;
}

static void write_guid(char *output, u64 value) {
    char digits[20];
    u32 count = 0;
    do {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value);
    for (u32 index = 0; index < count; index++) {
        output[index] = digits[count - index - 1];
    }
    output[count] = 0;
}

static void on_announce(void *locator, const NativeGstdString *name, const NativeGstdString *world, u32 game_type,
                        u32 current_players, u32 maximum_players) {
    AnnouncementState next;
    AnnouncementState *state = &next;
    copy_gstd(state->name, sizeof(state->name), name);
    copy_gstd(state->world, sizeof(state->world), world);
    state->game_type = game_type;
    state->current_players = current_players;
    state->maximum_players = maximum_players;
    state->guid = locator ? static_cast<const LocalServerLocatorView *>(locator)->guid : 0;
    while (std::atomic_flag_test_and_set_explicit(&announcement_lock, std::memory_order_acquire)) {
        svcSleepThread(0);
    }
    announcement = next;
    announcing = 1;
    std::atomic_flag_clear_explicit(&announcement_lock, std::memory_order_release);
}

static void on_stop() {
    announcing = 0;
}

void ip_announcement_reset() {
    announcing = 0;
}

static int valid_ping(const u8 *packet, u32 length) {
    if (!packet || length < 33u || (packet[0] != 0x01u && packet[0] != 0x02u)) {
        return 0;
    }
    return bytes_equal(packet + 9u, raknet_offline_magic, RAKNET_OFFLINE_MAGIC_SIZE);
}

int ip_announcement_reply(DatagramBackend *socket, const DatagramEndpoint *source, const void *packet, u32 length) {
    DiscoveryAdvertisement advertisement;
    char guid_text[32];
    u8 pong[MAX_ANNOUNCEMENT_BYTES + 64u];
    if (!announcing || !socket || !source || !valid_ping(static_cast<const u8 *>(packet), length)) {
        return 0;
    }
    if (std::atomic_flag_test_and_set_explicit(&announcement_lock, std::memory_order_acquire)) {
        return 1;
    }
    AnnouncementState snapshot = announcement;
    std::atomic_flag_clear_explicit(&announcement_lock, std::memory_order_release);
    const AnnouncementState *state = &snapshot;
    if (static_cast<const u8 *>(packet)[0] == 0x02u && state->current_players >= state->maximum_players) {
        return 1;
    }
    u64 guid = ip_host_service_peer_guid();
    if (!guid) {
        guid = state->guid;
    }
    write_guid(guid_text, guid);
    const char *game_type = "Survival";
    if (state->game_type == 1u) {
        game_type = "Creative";
    } else if (state->game_type == 2u) {
        game_type = "Adventure";
    }
    advertisement.name = state->name;
    advertisement.name_length = text_len(state->name);
    advertisement.version = "1.1.5";
    advertisement.version_length = 5u;
    advertisement.current_players = state->current_players;
    advertisement.maximum_players = state->maximum_players;
    advertisement.guid = guid_text;
    advertisement.guid_length = text_len(guid_text);
    advertisement.world = state->world;
    advertisement.world_length = text_len(state->world);
    advertisement.game_type = game_type;
    advertisement.game_type_length = text_len(game_type);
    u32 pong_length;
    int result = discovery_encode_unconnected_pong(&advertisement, load_be64(static_cast<const u8 *>(packet) + 1u),
                                                   guid, pong, sizeof(pong), &pong_length);
    if (!result) {
        result = datagram_backend_send(socket, source, pong, pong_length);
    }
    if (result) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_ip_announcement_pong_failed(result));
    }
    return 1;
}

int ip_announcement_install() {
    zero(&announce_hook, sizeof(announce_hook));
    announce_hook.target = SEAM_LocalWirelessServerLocator_announceServer;
    announce_hook.replacement = reinterpret_cast<u32>(on_announce);
    announce_hook.expected[0] = 0xE92D47F0u;
    announce_hook.expected[1] = 0xE1A06003u;
    if (s->host.install_hook(&announce_hook)) {
        return -117;
    }
    zero(&stop_hook, sizeof(stop_hook));
    stop_hook.target = SEAM_LocalWirelessServerLocator_stopAnnouncingServer;
    stop_hook.replacement = reinterpret_cast<u32>(on_stop);
    stop_hook.expected[0] = 0xE92D4010u;
    stop_hook.expected[1] = 0xEBFB0297u;
    return s->host.install_hook(&stop_hook) ? -118 : 0;
}
