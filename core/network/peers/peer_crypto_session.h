#ifndef NUMC3DS_PEER_CRYPTO_SESSION_H
#define NUMC3DS_PEER_CRYPTO_SESSION_H

#include "../auth/crypto.h"
#include "../../commands/native_types.h"

struct PeerCryptoSession;

/* create on the main thread, keep peer alive until retirement; key is copied */
PeerCryptoSession *peer_crypto_session_create(void *peer, const u8 key[32]);
/* Detaches peer and cancels queued work. peer_crypto_sessions_update frees the
   session after its jobs finish, callers must stop using it after retirement */
void peer_crypto_session_retire(PeerCryptoSession *session);
void peer_crypto_sessions_update();
void peer_crypto_session_flush(PeerCryptoSession *session);
/* copies input before returning, Exhausting queue space or memory marks the session failed */
void peer_crypto_session_send(PeerCryptoSession *session, const NativeGstdString *input);
/* initialize output before calling, returns 0 with a decrypted packet, 1 while pending, or 2 on failure */
int peer_crypto_session_receive(PeerCryptoSession *session, NativeGstdString *output);
int peer_crypto_session_batch_ready(const PeerCryptoSession *session);
/* native cipher virtuals run synchronously only while their stream has no jobs */
int peer_crypto_session_crypt(PeerCryptoSession *session, int decrypt, const void *input, void *output, u32 length);

#endif
