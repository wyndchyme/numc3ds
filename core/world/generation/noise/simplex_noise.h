#ifndef NUMC3DS_SIMPLEX_NOISE_H
#define NUMC3DS_SIMPLEX_NOISE_H

struct SimplexPosition2 {
    float x;
    float y;
};

struct SimplexPosition3 {
    float x;
    float y;
    float z;
};

struct SimplexNoise {
    float origin_x;
    float origin_y;
    float origin_z;
    int permutation[512];
};

float simplex_noise_sample_2d(const SimplexNoise *noise, const SimplexPosition2 *position);
float simplex_noise_sample_3d(const SimplexNoise *noise, const SimplexPosition3 *position);
int simplex_noise_install_hooks();

#endif
