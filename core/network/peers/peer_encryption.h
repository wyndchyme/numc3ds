#ifndef NUMC3DS_PEER_ENCRYPTION_H
#define NUMC3DS_PEER_ENCRYPTION_H

#include "../protocol/types.h"
int peer_encryption_install();
/* output must point to an initialized NativeGstdString, returns 0 and replaces output with the received packet, 1
   while pending, 2 on failure, or -1 to use native receive */
int peer_encryption_receive(void *peer, void *output);
/* flushes completed encrypted packets, returns nonzero when session state,
   queue limits and the shared memory budget allow a new batch */
int peer_encryption_prepare_batch(void *batch);

/* copies key into cipher and checksum state stored in encrypted_peer, returns 1 on success, or 0 if state already
   exists or initialization fails */
int peer_encryption_enable(void *encrypted_peer, const u8 key[32]);

#endif
