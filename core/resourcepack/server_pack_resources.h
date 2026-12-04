#ifndef NUMC3DS_SERVER_PACK_RESOURCES_H
#define NUMC3DS_SERVER_PACK_RESOURCES_H

#include "../rt.h"

struct PackInputFile;

/* pack pointers are borrowed from the native repository, Unbind after its
   active stacks have released the pack, before the pack itself is destroyed */
int server_pack_resources_bind(void *pack, const char *assets, const char *compiled);
int server_pack_resources_bind_native(void *pack, const char *assets);
u32 server_pack_resources_module_types(void *pack);
int server_pack_resources_prepare_native(void *pack);
int server_pack_resources_prepared_digest(void *pack, u8 digest[32]);
int server_pack_resources_content_digest(void *pack, const char *path, u8 digest[32]);
int server_pack_resources_input(void *pack, const char *resource, char *path, u32 capacity, u32 *bytes,
                                PackInputFile *file);
int server_pack_resources_size(void *pack, u64 *bytes);
int server_pack_resources_set_compiled(void *pack, const char *compiled);
int server_pack_resources_activate(const char *compiled);
void server_pack_resources_deactivate();
int server_pack_resources_compiled_path(const char *resource, char *path, u32 capacity);
/* canonical PNG name accepted by the native 3DST loader, including an already
   canonical location, its hash identifies the compiled image in the GPU cache */
int server_pack_resources_texture_path(const char *resource, char *path, u32 capacity);
void server_pack_resources_unbind(void *pack);
int server_pack_resources_contains(void *pack);
const char *server_pack_resources_directory(void *pack);
/* PackLayerReadFn for exact asset lookups, returned bytes belong to the mod heap */
int server_pack_resources_read(void *pack, const char *resource, u8 **bytes, u32 *length);
int server_pack_resources_path(void *pack, const char *resource, char *path, u32 capacity);

#endif
