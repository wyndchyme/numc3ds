#include "peer_capabilities.h"

constinit static PeerCapabilities *peers{};

void peer_capabilities_attach(PeerCapabilities *record, void *peer) {
    record->peer = peer;
    record->flags = 0;
    record->next = peers;
    peers = record;
}

void peer_capabilities_detach(PeerCapabilities *record) {
    PeerCapabilities **link = &peers;
    while (*link && *link != record) {
        link = &(*link)->next;
    }
    if (*link) {
        *link = record->next;
    }
    record->next = nullptr;
    record->peer = nullptr;
    record->flags = 0;
}

void peer_capabilities_set(void *peer, u32 flags) {
    for (PeerCapabilities *record = peers; record; record = record->next) {
        if (record->peer == peer) {
            record->flags = flags;
            return;
        }
    }
}

int peer_capabilities_has(void *peer, u32 flags) {
    for (const PeerCapabilities *record = peers; record; record = record->next) {
        if (record->peer == peer) {
            return (record->flags & flags) == flags;
        }
    }
    return 0;
}
