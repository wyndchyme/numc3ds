#ifndef NUMC3DS_CLIENT_MINIMAP_H
#define NUMC3DS_CLIENT_MINIMAP_H

#include "../../rt.h"

int client_minimap_begin(void *screen);
void client_minimap_end();
void client_minimap_tick();
int client_minimap_close(void *screen);
int client_minimap_lookup(void *level, u32 low, u32 high, void **data);
int client_minimap_install_sampling();
int client_minimap_install();

#endif
