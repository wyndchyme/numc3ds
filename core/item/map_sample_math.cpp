#include <bit>
#include "map_sample_math.h"
#include "../hook_manager.h"
#include "../seams.h"

static int scale_quotient(int value, int divisor) {
    if (divisor == 1) {
        return value;
    }
    const u32 scale = static_cast<u32>(divisor);
    if (divisor > 0 && std::has_single_bit(scale)) {
        const u32 magnitude = value < 0 ? 0u - static_cast<u32>(value) : static_cast<u32>(value);
        const u32 quotient = magnitude >> (std::bit_width(scale) - 1u);
        return static_cast<int>(value < 0 ? 0u - quotient : quotient);
    }
    return reinterpret_cast<int (*)(int, int)>(SEAM_SignedDivide)(value, divisor);
}

int map_sample_math_install() {
    static constexpr struct {
        u32 call;
        u32 expected;
    } divisions[] = {
        {SEAM_MapItem_updateMapData_playerXDivideCall, 0xEBEF576Cu},
        {SEAM_MapItem_updateMapData_playerZDivideCall, 0xEBEF5758u},
        {SEAM_MapItem_updateMapData_radiusDivideCall, 0xEBEF5753u},
        {SEAM_MapItem_updateMapData_centerXDivideCall, 0xEBEF5681u},
        {SEAM_MapItem_updateMapData_centerZDivideCall, 0xEBEF5678u},
        {SEAM_MapItem_updateMapData_heightDivideCall, 0xEBEF54C0u},
        {SEAM_MapItem_updateMapData_depthDivideCall, 0xEBEF547Eu},
    };
    /* these calls consume only the quotient, the row scheduler consumes the
       native divider's remainder as well and keeps its original call */
    for (const auto &division : divisions) {
        if (int result = hook_manager_patch_call(division.call, division.expected,
                                                 reinterpret_cast<u32>(scale_quotient))) {
            return result;
        }
    }
    return 0;
}
