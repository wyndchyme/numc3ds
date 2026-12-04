#include "noise_fast.h"

struct Gradient {
    float u;
    float v;
};

struct VerticalSample {
    int lattice;
    float fraction;
    float fade;
};

using ImprovedNoiseSizeCheck = char[sizeof(ImprovedNoise) == 0x80C ? 1 : -1];

/* chunk gen spends 1/5 of worker time here on old 3DS, keep helpers inline so each lattice corner is a few
   instructions not a call. math is unchanged (VFPv2 has no fused mul-add) so results are bit identical to bedrock */
#define NOISE_INLINE [[gnu::always_inline]] inline

NOISE_INLINE static int noise_floor(float value) {
    int integer = static_cast<int>(value);
    return static_cast<float>(integer) > value ? integer - 1 : integer;
}

NOISE_INLINE static float fade(float value) {
    return value * value * value * ((value * 6.0f - 15.0f) * value + 10.0f);
}

/* Improved Noise grad(): u is x for h < 8 else y; v is y for h < 4, x for h 12 and 14, otherwise z */
NOISE_INLINE static Gradient gradient(int hash, float x, float y, float z) {
    int h = hash & 15;
    float u = h < 8 ? x : y;
    float v = h < 4 ? y : ((h | 2) == 14 ? x : z);
    Gradient result = {(h & 1) ? -u : u, (h & 2) ? -v : v};
    return result;
}

/* Bedrock subtracts the first gradient sum before adding the second v term
   Combining the second gradient first changes single-precision rounding */
NOISE_INLINE static float gradient_delta(Gradient first, Gradient second) {
    return (second.u - (first.u + first.v)) + second.v;
}

NOISE_INLINE static float blend_x(Gradient first, Gradient second, float weight) {
    return gradient_delta(first, second) * weight + (first.u + first.v);
}

NOISE_INLINE static VerticalSample vertical_sample(const ImprovedNoise *noise, const NoisePosition *origin,
                                      const NoisePosition *scale, int y) {
    float coordinate = (origin->y + static_cast<float>(y)) * scale->y + noise->origin_y;
    int integer = noise_floor(coordinate);
    float fraction = coordinate - static_cast<float>(integer);
    VerticalSample sample = {integer & 255, fraction, fade(fraction)};
    return sample;
}

static void read_area_2d(const ImprovedNoise *noise, float *output, const NoisePosition *origin, int x_size, int z_size,
                         const NoisePosition *scale, float inverse_amplitude) {
    const int *p = noise->permutation;
    for (int x = 0; x < x_size; x++) {
        float coordinate_x = (origin->x + static_cast<float>(x)) * scale->x + noise->origin_x;
        int integer_x = noise_floor(coordinate_x);
        float fx = coordinate_x - static_cast<float>(integer_x);
        float weight_x = fade(fx);
        int left = p[p[integer_x & 255]];
        int right = p[p[(integer_x & 255) + 1]];
        for (int z = 0; z < z_size; z++) {
            float coordinate_z = (origin->z + static_cast<float>(z)) * scale->z + noise->origin_z;
            int integer_z = noise_floor(coordinate_z);
            float fz = coordinate_z - static_cast<float>(integer_z);
            int a = left + (integer_z & 255);
            int b = right + (integer_z & 255);
            Gradient g00 = gradient(p[a], fx, 0.0f, fz);
            /* the reference's first 2D corner multiplies x by a 0/1 mask */
            g00.u = static_cast<float>(~(p[a] >> 3) & 1) * fx;
            if (p[a] & 1) {
                g00.u = -g00.u;
            }
            Gradient g10 = gradient(p[b], fx - 1.0f, 0.0f, fz);
            Gradient g01 = gradient(p[a + 1], fx, 0.0f, fz - 1.0f);
            Gradient g11 = gradient(p[b + 1], fx - 1.0f, 0.0f, fz - 1.0f);
            float lower = blend_x(g00, g10, weight_x);
            float upper_base = g01.u + g01.v;
            float delta = (upper_base - lower) + gradient_delta(g01, g11) * weight_x;
            *output += (fade(fz) * delta + lower) * inverse_amplitude;
            ++output;
        }
    }
}

void improved_noise_read_area(const ImprovedNoise *noise, float *output, const NoisePosition *origin, int x_size,
                              int y_size, int z_size, const NoisePosition *scale, float amplitude) {
    float inverse_amplitude = 1.0f / amplitude;
    if (y_size == 1) {
        read_area_2d(noise, output, origin, x_size, z_size, scale, inverse_amplitude);
        return;
    }

    VerticalSample vertical[64];
    if (y_size <= 64) {
        for (int y = 0; y < y_size; y++) {
            vertical[y] = vertical_sample(noise, origin, scale, y);
        }
    }

    const int *p = noise->permutation;
    for (int x = 0; x < x_size; x++) {
        float coordinate_x = (origin->x + static_cast<float>(x)) * scale->x + noise->origin_x;
        int integer_x = noise_floor(coordinate_x);
        float fx = coordinate_x - static_cast<float>(integer_x);
        float weight_x = fade(fx);
        int left = p[integer_x & 255];
        int right = p[(integer_x & 255) + 1];
        for (int z = 0; z < z_size; z++) {
            float coordinate_z = (origin->z + static_cast<float>(z)) * scale->z + noise->origin_z;
            int integer_z = noise_floor(coordinate_z);
            float fz = coordinate_z - static_cast<float>(integer_z);
            float weight_z = fade(fz);
            int lattice_z = integer_z & 255;
            int previous_y = -1;
            float corners[4] = {};
            for (int y = 0; y < y_size; y++) {
                VerticalSample sample = y_size <= 64 ? vertical[y] : vertical_sample(noise, origin, scale, y);
                /* Bedrock keeps the four blends until the integer Y changes */
                if (sample.lattice != previous_y) {
                    int a = p[left + sample.lattice] + lattice_z;
                    int b = p[right + sample.lattice] + lattice_z;
                    int c = p[left + sample.lattice + 1] + lattice_z;
                    int d = p[right + sample.lattice + 1] + lattice_z;
                    float fy = sample.fraction;
                    corners[0] = blend_x(gradient(p[a], fx, fy, fz), gradient(p[b], fx - 1.0f, fy, fz), weight_x);
                    corners[1] =
                        blend_x(gradient(p[c], fx, fy - 1.0f, fz), gradient(p[d], fx - 1.0f, fy - 1.0f, fz), weight_x);
                    corners[2] = blend_x(gradient(p[a + 1], fx, fy, fz - 1.0f),
                                         gradient(p[b + 1], fx - 1.0f, fy, fz - 1.0f), weight_x);
                    corners[3] = blend_x(gradient(p[c + 1], fx, fy - 1.0f, fz - 1.0f),
                                         gradient(p[d + 1], fx - 1.0f, fy - 1.0f, fz - 1.0f), weight_x);
                    previous_y = sample.lattice;
                }
                float lower = (corners[1] - corners[0]) * sample.fade + corners[0];
                float delta = (corners[2] - lower) + (corners[3] - corners[2]) * sample.fade;
                *output += (weight_z * delta + lower) * inverse_amplitude;
                ++output;
            }
        }
    }
}
