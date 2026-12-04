#ifndef NUMC3DS_CLIENT_MINIMAP_CACHE_H
#define NUMC3DS_CLIENT_MINIMAP_CACHE_H
#include <3ds/types.h>

struct ClientMinimapCacheKey {
    u8 digest[32];
    bool valid;
};

struct MapSavedDataView;
void client_minimap_cache_select(const char *server, u16 port, const char *world, u32 world_length, u32 seed);
ClientMinimapCacheKey client_minimap_cache_current();
bool client_minimap_cache_load(const ClientMinimapCacheKey &key, MapSavedDataView *map);
bool client_minimap_cache_save(const ClientMinimapCacheKey &key, const MapSavedDataView *map);
#endif
