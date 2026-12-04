#ifndef NUMC3DS_MAP_TEXTURE_H
#define NUMC3DS_MAP_TEXTURE_H

#include "../../rt.h"

int map_texture_resource(u32 resource[5], void *data);
int map_texture_update(void *texture, void *data);
int map_texture_fill_blank(void *texture);
void *map_texture_upload(void *group, const u32 resource[5], void *data);

#endif
