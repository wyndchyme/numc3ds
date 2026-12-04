#ifndef NUMC3DS_NETWORK_VIEWS_H
#define NUMC3DS_NETWORK_VIEWS_H

#include "rt.h"
#include "native_string.h"

struct NetworkHandlerView {
    u8 reserved00[0xC];
    void *instance;
    void *local_connector;
    u8 reserved14[0x8];
    u8 *connections_begin;
    u8 *connections_end;
    u8 reserved24[0x8];
    void *observer;
    u8 reserved30[0x2C];
    void *client;
};

static_assert(offsetof(NetworkHandlerView, instance) == 0xC, "NetworkHandlerView.instance");
static_assert(offsetof(NetworkHandlerView, local_connector) == 0x10, "NetworkHandlerView.local_connector");
static_assert(offsetof(NetworkHandlerView, connections_begin) == 0x1C, "NetworkHandlerView.connections_begin");
static_assert(offsetof(NetworkHandlerView, connections_end) == 0x20, "NetworkHandlerView.connections_end");
static_assert(offsetof(NetworkHandlerView, observer) == 0x2C, "NetworkHandlerView.observer");
static_assert(offsetof(NetworkHandlerView, client) == 0x5C, "NetworkHandlerView.client");

struct NetworkConnectionView {
    u8 reserved00[0x18];
    u32 identifier;
    u8 reserved1c[0x10];
    void *compressed_peer;
    void *batched_peer;
    u8 reserved34[0xC];
    u8 disconnected;
};

static_assert(offsetof(NetworkConnectionView, identifier) == 0x18, "NetworkConnectionView.identifier");
static_assert(offsetof(NetworkConnectionView, compressed_peer) == 0x2C, "NetworkConnectionView.compressed_peer");
static_assert(offsetof(NetworkConnectionView, batched_peer) == 0x30, "NetworkConnectionView.batched_peer");
static_assert(offsetof(NetworkConnectionView, disconnected) == 0x40, "NetworkConnectionView.disconnected");

/* Batched, compressed and encrypted NetworkPeer wrappers forward to the peer stored after their vtable */
struct NetworkPeerWrapperView {
    u32 vtable;
    void *inner;
};

static_assert(offsetof(NetworkPeerWrapperView, inner) == 4, "NetworkPeerWrapperView.inner");

/* EncryptedNetworkPeer holds the cipher and checksum the protocol port installs, then counts frames each way */
struct EncryptedNetworkPeerView {
    u32 vtable;
    void *inner;
    void *cipher;
    void *checksum;
    u64 send_counter;
    u64 receive_counter;
};

static_assert(offsetof(EncryptedNetworkPeerView, cipher) == 8, "EncryptedNetworkPeerView.cipher");
static_assert(offsetof(EncryptedNetworkPeerView, checksum) == 12, "EncryptedNetworkPeerView.checksum");
static_assert(offsetof(EncryptedNetworkPeerView, send_counter) == 16, "EncryptedNetworkPeerView.send_counter");
static_assert(offsetof(EncryptedNetworkPeerView, receive_counter) == 24, "EncryptedNetworkPeerView.receive_counter");

struct RakNetInstanceView {
    u8 reserved00[0x4C];
    void *peer;
    u8 reserved50[0x9C];
    u32 maximum_connections;
};

static_assert(offsetof(RakNetInstanceView, peer) == 0x4C, "RakNetInstanceView.peer");
static_assert(offsetof(RakNetInstanceView, maximum_connections) == 0xEC, "RakNetInstanceView.maximum_connections");
static_assert(sizeof(RakNetInstanceView) == 0xF0, "RakNetInstanceView prefix");

struct RakNetStartupView {
    u8 started;
    u8 reserved01[3];
    s32 port;
    s32 secondary_port;
};

static_assert(offsetof(RakNetStartupView, port) == 4, "RakNetStartupView.port");
static_assert(offsetof(RakNetStartupView, secondary_port) == 8, "RakNetStartupView.secondary_port");
static_assert(sizeof(RakNetStartupView) == 12, "RakNetStartupView size");

struct RakPeerView {
    u8 reserved00[0x3C0];
    u64 guid;
};

static_assert(offsetof(RakPeerView, guid) == 0x3C0, "RakPeerView.guid");

struct ServerNetworkHandlerView {
    u8 reserved00[0xC];
    void *level;
    u8 reserved10[0x4];
    void *network;
    u8 reserved18[0x8];
    void *sender;
    u8 reserved24[0x50];
    u8 authenticated;
    u8 reserved75[0x2F];
    int maximum_players;
    void *pending_login;
};

static_assert(offsetof(ServerNetworkHandlerView, level) == 0xC, "ServerNetworkHandlerView.level");
static_assert(offsetof(ServerNetworkHandlerView, network) == 0x14, "ServerNetworkHandlerView.network");
static_assert(offsetof(ServerNetworkHandlerView, sender) == 0x20, "ServerNetworkHandlerView.sender");
static_assert(offsetof(ServerNetworkHandlerView, authenticated) == 0x74, "ServerNetworkHandlerView.authenticated");
static_assert(offsetof(ServerNetworkHandlerView, maximum_players) == 0xA4, "ServerNetworkHandlerView.maximum_players");
static_assert(offsetof(ServerNetworkHandlerView, pending_login) == 0xA8, "ServerNetworkHandlerView.pending_login");

struct ClientNetworkHandlerView {
    u8 reserved00[4];
    void *network;
    void *packet_sender;
    u8 reserved0c[0x8];
    void *game;
    void *level;
    u8 reserved1c[0x1];
    u8 ready;
    u8 reserved1e[0x2];
    void *sender;
    void *client;
    u8 reserved28[0x4];
    u32 connected;
};

static_assert(offsetof(ClientNetworkHandlerView, game) == 0x14, "ClientNetworkHandlerView.game");
static_assert(offsetof(ClientNetworkHandlerView, network) == 4, "ClientNetworkHandlerView.network");
static_assert(offsetof(ClientNetworkHandlerView, packet_sender) == 8, "ClientNetworkHandlerView.packet_sender");
static_assert(offsetof(ClientNetworkHandlerView, level) == 0x18, "ClientNetworkHandlerView.level");
static_assert(offsetof(ClientNetworkHandlerView, ready) == 0x1D, "ClientNetworkHandlerView.ready");
static_assert(offsetof(ClientNetworkHandlerView, sender) == 0x20, "ClientNetworkHandlerView.sender");
static_assert(offsetof(ClientNetworkHandlerView, client) == 0x24, "ClientNetworkHandlerView.client");
static_assert(offsetof(ClientNetworkHandlerView, connected) == 0x2C, "ClientNetworkHandlerView.connected");

struct PendingLoginView {
    u8 reserved00[0x28];
    NativeGstdString public_key;
    NativeGstdString salt;
};

static_assert(offsetof(PendingLoginView, public_key) == 0x28, "PendingLoginView.public_key");
static_assert(offsetof(PendingLoginView, salt) == 0x2C, "PendingLoginView.salt");

struct MultiplayerServiceView {
    u8 reserved00[0xC0];
    void *host;
};

static_assert(offsetof(MultiplayerServiceView, host) == 0xC0, "MultiplayerServiceView.host");

struct MinecraftSessionOwnerView {
    u8 reserved00[0x5C];
    void *session;
};

static_assert(offsetof(MinecraftSessionOwnerView, session) == 0x5C, "MinecraftSessionOwnerView.session");

struct MinecraftSessionView {
    u8 reserved00[0xC];
    void *server_handler;
};

static_assert(offsetof(MinecraftSessionView, server_handler) == 0xC, "MinecraftSessionView.server_handler");

#endif
