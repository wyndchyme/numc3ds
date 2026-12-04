#ifndef NUMC3DS_SERVER_PACK_KEYS_H
#define NUMC3DS_SERVER_PACK_KEYS_H

#include "server_pack_packets.h"

void server_pack_keys_begin();
void server_pack_keys_string(const NativeGstdString *value);
void server_pack_keys_content(const NativeGstdString *value);
int server_pack_keys_finish();
int server_pack_keys_apply(ServerPackOffer *offers, u32 count);

#endif
