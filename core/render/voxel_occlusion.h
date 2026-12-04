#ifndef NUMC3DS_VOXEL_OCCLUSION_H
#define NUMC3DS_VOXEL_OCCLUSION_H

using VoxelOcclusionFace = int (*)(void *context, const int *cell, const int *front);

/* Charges plane and cell probes before querying current exposed opaque faces
   a missing proof, including an exhausted budget, keeps the box visible */
int voxel_occlusion_hides_box(unsigned *budget, const float *eye, const float *low, const float *high,
                              VoxelOcclusionFace opaque, void *context);

#endif
