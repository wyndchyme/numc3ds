#ifndef NUMC3DS_CORE_RENDER_LEAF_CULL_FAST_H
#define NUMC3DS_CORE_RENDER_LEAF_CULL_FAST_H

int leaf_cull_fast_install_hook();
int leaf_transparency_enabled();
void leaf_set_graphics_mode(int fancy);
void leaf_refresh_graphics_mode(int force);

#endif
