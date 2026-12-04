#ifndef NUMC3DS_PEER_CAPABILITIES_H
#define NUMC3DS_PEER_CAPABILITIES_H

#include "../protocol/types.h"

enum { PEER_CAPABILITY_HOST_PAUSE = 1, PEER_CAPABILITY_NATIVE_PACKS = 2 };

struct PeerCapabilities {
    PeerCapabilities *next;
    void *peer;
    u32 flags;
};

/* records belong to the authenticated peer and detach before it is destroyed */
void peer_capabilities_attach(PeerCapabilities *record, void *peer);
void peer_capabilities_detach(PeerCapabilities *record);
void peer_capabilities_set(void *peer, u32 flags);
int peer_capabilities_has(void *peer, u32 flags);

#endif
