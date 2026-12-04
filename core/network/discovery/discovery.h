#ifndef NUMC3DS_DISCOVERY_H
#define NUMC3DS_DISCOVERY_H

#include "../platform/datagram_backend.h"
#include "../protocol/protocol.h"

enum {
    DISCOVERY_FIELD_BYTES = 160,
    DISCOVERY_GUID_BYTES = 80,
};

struct DiscoveryAdvertisement {
    const char *name;
    u32 name_length;
    const char *version;
    u32 version_length;
    u32 current_players;
    u32 maximum_players;
    const char *guid;
    u32 guid_length;
    const char *world;
    u32 world_length;
    const char *game_type;
    u32 game_type_length;
};

struct DiscoveryRecord {
    char name[DISCOVERY_FIELD_BYTES];
    char version[DISCOVERY_FIELD_BYTES];
    char guid[DISCOVERY_GUID_BYTES];
    char world[DISCOVERY_FIELD_BYTES];
    char game_type[DISCOVERY_FIELD_BYTES];
    u32 protocol;
    s32 current_players;
    s32 maximum_players;
    u64 server_guid;
    DatagramEndpoint endpoint;
    u32 observed_ms;
    u8 custom;
};

int discovery_build_unconnected_ping(void *output, u32 capacity, u64 timestamp, u64 client_guid, u32 *length);
int discovery_encode_announcement(const DiscoveryAdvertisement *advertisement, void *output, u32 capacity, u32 *length);
int discovery_encode_unconnected_pong(const DiscoveryAdvertisement *advertisement, u64 timestamp, u64 server_guid,
                                      void *output, u32 capacity, u32 *length);
int discovery_decode_announcement(const void *payload, u32 length, DiscoveryRecord *record);
int discovery_decode_unconnected_pong(const void *payload, u32 length, DiscoveryRecord *record);
int discovery_record_same_identity(const DiscoveryRecord *left, const DiscoveryRecord *right);

#endif
