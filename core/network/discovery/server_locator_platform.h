#ifndef NUMC3DS_SERVER_LOCATOR_PLATFORM_H
#define NUMC3DS_SERVER_LOCATOR_PLATFORM_H

#include "server_locator.h"

ServerLocator *server_locator_platform_instance();
int server_locator_platform_find(u64 guid, u32 now_ms);
void server_locator_platform_stop();
void server_locator_platform_destroy();

#endif
