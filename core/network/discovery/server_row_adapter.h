#ifndef NUMC3DS_SERVER_ROW_ADAPTER_H
#define NUMC3DS_SERVER_ROW_ADAPTER_H

#include "discovery.h"
#include "server_repository.h"
#include "../invites/invite_code.h"

void server_row_adapter_reset_connections();
void server_row_adapter_clear(void *screen);
u32 server_row_adapter_count(const void *screen);
const void *server_row_adapter_connection(const void *screen, u32 index);
int server_row_adapter_append_record(void *screen, const DiscoveryRecord *record);
int server_row_adapter_append_entry(void *screen, const ServerEntry *entry, const DiscoveryRecord *status);
int server_row_adapter_connection_endpoint(const void *connection, DatagramEndpoint *endpoint);
int server_row_adapter_invite_code(const void *connection, char code[INVITE_CODE_BYTES]);

#endif
