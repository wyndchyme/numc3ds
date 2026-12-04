#ifndef NUMC3DS_PACK_STORAGE_CACHE_H
#define NUMC3DS_PACK_STORAGE_CACHE_H
#include "../rt.h"

enum PackStorageKind {
    PACK_STORAGE_DOWNLOADS,
    PACK_STORAGE_STACKS,
    PACK_STORAGE_HOST,
    PACK_STORAGE_FINGERPRINTS,
    PACK_STORAGE_COUNT
};
const char *pack_storage_cache_root(PackStorageKind kind);
/* the part of path after "<root>/", or nullptr when path is not inside that cache root */
const char *pack_storage_cache_entry(PackStorageKind kind, const char *path);
#endif
