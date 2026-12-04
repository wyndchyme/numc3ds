#include "simplex_noise.h"

using SimplexNoiseSizeCheck = char[sizeof(SimplexNoise) == 0x80C ? 1 : -1];

static const int gradients[12][3] = {
    {1, 1, 0},  {-1, 1, 0},  {1, -1, 0}, {-1, -1, 0}, {1, 0, 1},  {-1, 0, 1},
    {1, 0, -1}, {-1, 0, -1}, {0, 1, 1},  {0, -1, 1},  {0, 1, -1}, {0, -1, -1},
};

/* the reference decrements at zero and negative integers as well */
static int lattice_coordinate(float coordinate) {
    int integer = static_cast<int>(coordinate);
    return coordinate <= 0.0f ? integer - 1 : integer;
}

static const int *gradient_for_hash(unsigned hash) {
    /* Permutation entries are 0..255, use reciprocal division on ARM11 */
    unsigned quotient = static_cast<unsigned>((static_cast<unsigned long long>(hash) * 0x2AAAAAABu) >> 33);
    return gradients[hash - quotient * 12u];
}

static float contribution_2d(int hash, float x, float y) {
    float attenuation = (0.5f - x * x) - y * y;
    if (attenuation < 0.0f) {
        return 0.0f;
    }
    const int *gradient = gradient_for_hash(static_cast<unsigned>(hash));
    attenuation *= attenuation;
    float weight = attenuation * attenuation;
    return weight * (static_cast<float>(gradient[1]) * y + static_cast<float>(gradient[0]) * x);
}

float simplex_noise_sample_2d(const SimplexNoise *noise, const SimplexPosition2 *position) {
    /* exact startup values of Bedrock SimplexNoise::F2 and G2 */
    const float skew_factor = 0x1.76cf5cp-2f;
    const float unskew_factor = 0x1.b0cb18p-3f;
    float skew = (position->y + position->x) * skew_factor;
    int i = lattice_coordinate(skew + position->x);
    int j = lattice_coordinate(skew + position->y);
    float unskew = static_cast<float>(i + j) * unskew_factor;
    float x0 = position->x + (unskew - static_cast<float>(i));
    float y0 = position->y + (unskew - static_cast<float>(j));
    int i1 = x0 > y0;
    int j1 = i1 ^ 1;
    float x1 = unskew_factor + (x0 - static_cast<float>(i1));
    float y1 = (y0 - static_cast<float>(j1)) + unskew_factor;
    float twice_unskew = unskew_factor + unskew_factor;
    float x2 = (x0 + -1.0f) + twice_unskew;
    float y2 = (y0 + -1.0f) + twice_unskew;
    const int *p = noise->permutation;
    i &= 255;
    j &= 255;
    float first = contribution_2d(p[i + p[j]], x0, y0);
    float second = contribution_2d(p[i + i1 + p[j + j1]], x1, y1);
    float third = contribution_2d(p[i + 1 + p[j + 1]], x2, y2);
    return ((second + first) + third) * 70.0f;
}

static float contribution_3d(int hash, float x, float y, float z) {
    float attenuation = (0.6f - x * x) - (z * z + y * y);
    if (attenuation < 0.0f) {
        return 0.0f;
    }
    const int *gradient = gradient_for_hash(static_cast<unsigned>(hash));
    attenuation *= attenuation;
    float weight = attenuation * attenuation;
    return weight * ((static_cast<float>(gradient[1]) * y + static_cast<float>(gradient[0]) * x) +
                     static_cast<float>(gradient[2]) * z);
}

float simplex_noise_sample_3d(const SimplexNoise *noise, const SimplexPosition3 *position) {
    const float skew_factor = 0x1.555556p-2f;
    const float unskew_factor = 0x1.555556p-3f;
    float skew = ((position->y + position->x) + position->z) * skew_factor;
    int i = lattice_coordinate(skew + position->x);
    int j = lattice_coordinate(skew + position->y);
    int k = lattice_coordinate(skew + position->z);
    float unskew = static_cast<float>((i + j) + k) * unskew_factor;
    float x0 = position->x + (unskew - static_cast<float>(i));
    float y0 = position->y + (unskew - static_cast<float>(j));
    float z0 = position->z + (unskew - static_cast<float>(k));
    int i1, j1, k1, i2, j2, k2;
    if (x0 >= y0) {
        if (y0 >= z0) {
            i1 = 1;
            j1 = 0;
            k1 = 0;
            i2 = 1;
            j2 = 1;
            k2 = 0;
        } else if (x0 >= z0) {
            i1 = 1;
            j1 = 0;
            k1 = 0;
            i2 = 1;
            j2 = 0;
            k2 = 1;
        } else {
            i1 = 0;
            j1 = 0;
            k1 = 1;
            i2 = 1;
            j2 = 0;
            k2 = 1;
        }
    } else if (y0 < z0) {
        i1 = 0;
        j1 = 0;
        k1 = 1;
        i2 = 0;
        j2 = 1;
        k2 = 1;
    } else if (x0 < z0) {
        i1 = 0;
        j1 = 1;
        k1 = 0;
        i2 = 0;
        j2 = 1;
        k2 = 1;
    } else {
        i1 = 0;
        j1 = 1;
        k1 = 0;
        i2 = 1;
        j2 = 1;
        k2 = 0;
    }
    float x1 = (x0 - static_cast<float>(i1)) + unskew_factor;
    float y1 = (y0 - static_cast<float>(j1)) + unskew_factor;
    float z1 = (z0 - static_cast<float>(k1)) + unskew_factor;
    float x2 = (x0 - static_cast<float>(i2)) + skew_factor;
    float y2 = (y0 - static_cast<float>(j2)) + skew_factor;
    float z2 = (z0 - static_cast<float>(k2)) + skew_factor;
    float x3 = x0 + -0.5f;
    float y3 = y0 + -0.5f;
    float z3 = z0 + -0.5f;
    const int *p = noise->permutation;
    i &= 255;
    j &= 255;
    k &= 255;
    float first = contribution_3d(p[i + p[j + p[k]]], x0, y0, z0);
    float second = contribution_3d(p[i + i1 + p[j + j1 + p[k + k1]]], x1, y1, z1);
    float third = contribution_3d(p[i + i2 + p[j + j2 + p[k + k2]]], x2, y2, z2);
    float fourth = contribution_3d(p[i + 1 + p[j + 1 + p[k + 1]]], x3, y3, z3);
    return (((second + first) + third) + fourth) * 32.0f;
}
