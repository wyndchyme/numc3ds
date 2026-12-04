#ifndef NUMC3DS_LEAF_OCCLUSION_H
#define NUMC3DS_LEAF_OCCLUSION_H

int leaf_occlusion_install_hook();

/* BlockOccluder::_shouldOccludeLeaves(face, AABB, pos). `occluder` is the face mask whose second word is the
   region cache */
int leaf_occlusion_should_occlude(void *occluder, int face, const void *aabb, const int *position);
int leaf_occlusion_is_hidden(void *cache, const int *position);

#endif
