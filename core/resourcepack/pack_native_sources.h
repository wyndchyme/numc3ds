#ifndef NUMC3DS_PACK_NATIVE_SOURCES_H
#define NUMC3DS_PACK_NATIVE_SOURCES_H
#include "conversion/pack_native_prepare.h"
struct PackNativeSource;
/* prepare returns an owned snapshot without publishing repository state
   publish consumes that reference after the preparation worker has joined */
PackNativeSource *pack_native_sources_prepare(const char *directory, const char *uuid, const char *version);
void pack_native_sources_publish(PackNativeSource *source);
u32 pack_native_sources_memory(const PackNativeSource *source);
/* prepared source snapshots last for the resource repository's lifetime
   explicit source refresh invalidates the snapshot before preparing again */
PackNativeSource *pack_native_sources_acquire(const char *directory);
const PackNativeInventory *pack_native_sources_inventory(const PackNativeSource *source);
const u8 *pack_native_sources_digest(const PackNativeSource *source);
void pack_native_sources_release(PackNativeSource *source);
#endif
