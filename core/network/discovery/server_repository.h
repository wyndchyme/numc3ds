#ifndef NUMC3DS_SERVER_REPOSITORY_H
#define NUMC3DS_SERVER_REPOSITORY_H

#include "server_address.h"

enum {
    SERVER_ENTRY_NAME_BYTES = 64,
    SERVER_ENTRY_ADDRESS_BYTES = 96,
};

struct ServerEntry {
    char name[SERVER_ENTRY_NAME_BYTES];
    char address[SERVER_ENTRY_ADDRESS_BYTES];
    u16 port;
};

int server_repository_load();
u32 server_repository_saved_count();
const ServerEntry *server_repository_saved(u32 index);
int server_repository_save(const ServerEntry *entry, s32 replace_index);
int server_repository_remove(u32 index);

#endif
