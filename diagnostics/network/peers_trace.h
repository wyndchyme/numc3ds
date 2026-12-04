#ifndef NUMC3DS_DIAGNOSTIC_NETWORK_PEERS_TRACE_H
#define NUMC3DS_DIAGNOSTIC_NETWORK_PEERS_TRACE_H

#include "../network_debug.h"

void diagnostic_handshake_activation_rejected(const char *reason, u32 length);
void diagnostic_peer_crypto_failed(u32 outgoing, u32 incoming);

#endif
