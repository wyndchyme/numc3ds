#include <3ds/types.h>
#include <3ds.h>
#include "system_tick.h"

unsigned long long system_tick() {
    return svcGetSystemTick();
}
