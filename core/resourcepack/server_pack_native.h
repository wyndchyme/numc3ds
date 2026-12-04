#ifndef NUMC3DS_SERVER_PACK_NATIVE_H
#define NUMC3DS_SERVER_PACK_NATIVE_H

#include "server_pack_packets.h"
#include "conversion/pack_stack_fingerprint.h"

struct ServerPackNative;

ServerPackNative *server_pack_native_begin(void *game);
int server_pack_native_register(ServerPackNative *native, const ServerPackOffer *offer, const char *assets);
/* use a pack we already have locally (built in theme, installed pack) for the offer's UUID + version
   1 = used, 0 = no match, -1 = failed. repo keeps ownership */
int server_pack_native_use_local(ServerPackNative *native, const ServerPackOffer *offer);
PackStackFingerprint *server_pack_native_prepare(ServerPackNative *native, const void *stack_packet);
int server_pack_native_set_compiled(ServerPackNative *native, const char *directory);
int server_pack_native_apply(ServerPackNative *native, const void *stack_packet);
void server_pack_native_release_preparation(ServerPackNative *native);
/* clears native server stacks before releasing the repository's registrations */
void server_pack_native_close(ServerPackNative *native);

#endif
