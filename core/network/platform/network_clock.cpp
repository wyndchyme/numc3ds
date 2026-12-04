#include <3ds/types.h>
#include <3ds.h>
#include "network_clock.h"

u32 network_clock_ticks() {
    return static_cast<u32>(svcGetSystemTick());
}
