#ifndef NUMC3DS_PEER_CRYPTO_WORKER_H
#define NUMC3DS_PEER_CRYPTO_WORKER_H

#include "peer_crypto_job.h"

/* Main-thread operations, the worker borrows the job through release, a failed submission keeps no reference
   cancellation still requires a completed poll */
int peer_crypto_worker_submit(PeerCryptoJob *job);
int peer_crypto_worker_finished(const PeerCryptoJob *job);
void peer_crypto_worker_cancel(PeerCryptoJob *job);
int peer_crypto_worker_release(PeerCryptoJob *job);

#endif
