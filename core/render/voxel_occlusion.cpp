#include "voxel_occlusion.h"
#include <array>

/* Cinnabar meshing::occlusion::OcclusionBudget::hides_box, revision
   ebef1f70e0c3f963ad62e45a43df86c100b980b4 */
enum { MAX_PLANES = 64, EYE_GAP = 1 };
static constexpr double rounding_margin = 0.0001;
static constexpr double coordinate_limit = 8000000.0;
static constexpr std::array across_axes{std::array{1u, 2u}, std::array{2u, 0u}, std::array{0u, 1u}};

static double absolute(double value) {
    return value < 0.0 ? -value : value;
}

static int floor_integer(double value) {
    int whole = static_cast<int>(value);
    return value < static_cast<double>(whole) ? whole - 1 : whole;
}

static int ceil_integer(double value) {
    int whole = static_cast<int>(value);
    return value > static_cast<double>(whole) ? whole + 1 : whole;
}

static int charge(unsigned *budget) {
    if (!*budget) {
        return 0;
    }
    --*budget;
    return 1;
}

int voxel_occlusion_hides_box(unsigned *budget, const float *eye_input, const float *low_input, const float *high_input,
                              VoxelOcclusionFace opaque, void *context) {
    double eye[3], low[3], high[3], distance[3];
    unsigned axis = 0;
    for (unsigned i = 0; i < 3; i++) {
        eye[i] = eye_input[i];
        low[i] = low_input[i];
        high[i] = high_input[i];
        if (!__builtin_isfinite(eye[i]) || !__builtin_isfinite(low[i]) || !__builtin_isfinite(high[i]) ||
            absolute(eye[i]) > coordinate_limit || absolute(low[i]) > coordinate_limit ||
            absolute(high[i]) > coordinate_limit || low[i] > high[i]) {
            return 0;
        }
        double before = low[i] - eye[i];
        double after = eye[i] - high[i];
        distance[i] = before > after ? before : after;
        if (distance[i] >= distance[axis]) {
            axis = i;
        }
    }
    if (distance[axis] <= static_cast<int>(EYE_GAP) + 1.0) {
        return 0;
    }
    int positive = eye[axis] < low[axis];
    int first = positive ? ceil_integer(eye[axis]) + EYE_GAP : floor_integer(eye[axis]) - 1 - EYE_GAP;
    const auto &across = across_axes[axis];
    double slopes_low[2], slopes_high[2], margin[2];
    for (unsigned i = 0; i < 2; i++) {
        double minimum = __builtin_inf(), maximum = -__builtin_inf();
        margin[i] = rounding_margin;
        for (unsigned side = 0; side < 2; side++) {
            double edge = side ? high[across[i]] : low[across[i]];
            for (unsigned depth = 0; depth < 2; depth++) {
                double plane = depth ? high[axis] : low[axis];
                double slope = (edge - eye[across[i]]) / (plane - eye[axis]);
                if (slope < minimum) {
                    minimum = slope;
                }
                if (slope > maximum) {
                    maximum = slope;
                }
                double error = 2.0 * rounding_margin * (1.0 + absolute(slope));
                if (error > margin[i]) {
                    margin[i] = error;
                }
            }
        }
        slopes_low[i] = positive ? minimum : maximum;
        slopes_high[i] = positive ? maximum : minimum;
    }
    for (int step = 0; step < MAX_PLANES; step++) {
        if (!charge(budget)) {
            return 0;
        }
        int cell = first + (positive ? step : -step);
        if ((positive && cell + 1 >= low[axis]) || (!positive && cell <= high[axis])) {
            break;
        }
        double delta = static_cast<double>(cell + !positive) - eye[axis];
        int minimum[2], maximum[2];
        for (unsigned i = 0; i < 2; i++) {
            double a = eye[across[i]] + delta * slopes_low[i] - margin[i];
            double b = eye[across[i]] + delta * slopes_high[i] + margin[i];
            if (!__builtin_isfinite(a) || !__builtin_isfinite(b) || absolute(a) > 2.0 * coordinate_limit ||
                absolute(b) > 2.0 * coordinate_limit) {
                return 0;
            }
            minimum[i] = floor_integer(a);
            maximum[i] = floor_integer(b);
        }
        int covered = 1;
        for (int x = minimum[0]; covered && x <= maximum[0]; x++) {
            for (int y = minimum[1]; y <= maximum[1]; y++) {
                if (!charge(budget) || !charge(budget)) {
                    return 0;
                }
                int position[3], front[3];
                position[axis] = front[axis] = cell;
                position[across[0]] = front[across[0]] = x;
                position[across[1]] = front[across[1]] = y;
                front[axis] += positive ? -1 : 1;
                if (!opaque(context, position, front)) {
                    covered = 0;
                    break;
                }
            }
        }
        if (covered) {
            return 1;
        }
    }
    return 0;
}
