#ifndef NUMC3DS_IMPROVED_NOISE_H
#define NUMC3DS_IMPROVED_NOISE_H

struct NoisePosition {
    float x;
    float y;
    float z;
};

struct ImprovedNoise {
    float origin_x;
    float origin_y;
    float origin_z;
    int permutation[512];
};

void improved_noise_read_area(const ImprovedNoise *noise, float *output, const NoisePosition *origin, int x_size,
                              int y_size, int z_size, const NoisePosition *scale, float amplitude);

#endif
