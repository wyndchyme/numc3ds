#ifndef NUMC3DS_RESOURCE_PACK_HOOKS_H
#define NUMC3DS_RESOURCE_PACK_HOOKS_H

int resource_pack_install_hooks();
/* resolves immutable native cache inputs without the active compiled override */
int resource_pack_resolve_native_cache(void *location, void *output);

#endif
