#ifndef NUMC3DS_SOCKET_VIEWS_H
#define NUMC3DS_SOCKET_VIEWS_H

#include "../../rt.h"

struct RakNetSystemAddressView {
    u8 family;
    u8 reserved01;
    u16 port_network;
    u32 address_network;
    u16 port;
    u16 system_index;
};

static_assert(offsetof(RakNetSystemAddressView, port_network) == 2, "RakNetSystemAddressView.port_network");
static_assert(offsetof(RakNetSystemAddressView, address_network) == 4, "RakNetSystemAddressView.address_network");
static_assert(offsetof(RakNetSystemAddressView, port) == 8, "RakNetSystemAddressView.port");
static_assert(offsetof(RakNetSystemAddressView, system_index) == 10, "RakNetSystemAddressView.system_index");
static_assert(sizeof(RakNetSystemAddressView) == 12, "RakNetSystemAddressView size");

struct RakNetBindParametersView {
    u16 port;
    u8 reserved02[30];
};

static_assert(sizeof(RakNetBindParametersView) == 32, "RakNetBindParametersView size");

struct RakNetSocketView {
    u8 reserved00[0xC];
    RakNetSystemAddressView address;
    u32 user_socket_index;
    RakNetBindParametersView descriptor;
    u8 mode;
};

static_assert(offsetof(RakNetSocketView, address) == 0xC, "RakNetSocketView.address");
static_assert(offsetof(RakNetSocketView, user_socket_index) == 0x18, "RakNetSocketView.user_socket_index");
static_assert(offsetof(RakNetSocketView, descriptor) == 0x1C, "RakNetSocketView.descriptor");
static_assert(offsetof(RakNetSocketView, mode) == 0x3C, "RakNetSocketView.mode");
static_assert(sizeof(RakNetSocketView) == 0x40, "RakNetSocketView prefix");

struct RakNetSendParametersView {
    void *payload;
    u32 length;
    RakNetSystemAddressView address;
};

static_assert(offsetof(RakNetSendParametersView, length) == 4, "RakNetSendParametersView.length");
static_assert(offsetof(RakNetSendParametersView, address) == 8, "RakNetSendParametersView.address");
static_assert(sizeof(RakNetSendParametersView) == 20, "RakNetSendParametersView prefix");

struct RakNetSocketDescriptorView {
    u16 port;
    u8 reserved02[0x32];
};

static_assert(sizeof(RakNetSocketDescriptorView) == 0x34, "RakNetSocketDescriptorView size");

#endif
