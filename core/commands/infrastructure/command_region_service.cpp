#include "../command_region.h"

int command_region_from_bounds(const int first[3], const int second[3], int limit, CommandRegion *out) {
    unsigned long long volume = 1;
    if (!first || !second || !out) {
        return 0;
    }
    for (int axis = 0; axis < 3; axis++) {
        out->minimum[axis] = first[axis] < second[axis] ? first[axis] : second[axis];
        out->maximum[axis] = first[axis] > second[axis] ? first[axis] : second[axis];
    }
    for (int axis = 0; axis < 3; axis++) {
        unsigned long long width = static_cast<long long>(out->maximum[axis]) - out->minimum[axis] + 1;
        if (width > 0x7fffffffu || volume > 0x7fffffffu / width) {
            out->volume = 0x7fffffff;
            return 0;
        }
        volume *= width;
    }
    out->volume = static_cast<int>(volume);
    return volume <= static_cast<unsigned>(limit);
}

int command_region_destination(const CommandRegion *region, const int destination[3], int maximum[3]) {
    for (unsigned axis = 0; axis < 3; axis++) {
        long long coordinate =
            static_cast<long long>(destination[axis]) + region->maximum[axis] - region->minimum[axis];
        if (coordinate > 2147483647LL) {
            return 0;
        }
        maximum[axis] = static_cast<int>(coordinate);
    }
    return 1;
}
