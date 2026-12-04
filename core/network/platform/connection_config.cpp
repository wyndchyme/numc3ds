#include "connection_config.h"
#include <3ds.h>

s32 connection_configure_eula(void *config) {
    s32 result = srvInit();
    if (R_FAILED(result)) {
        return result;
    }
    result = acInit();
    if (R_SUCCEEDED(result)) {
        u32 *buffers = getThreadStaticBuffers();
        const u32 descriptor = buffers[0];
        const u32 address = buffers[1];
        // the homebrew AC API requests EULA version 0.0 for connections to independent servers
        result = ACU_SetRequestEulaVersion(static_cast<acuConfig *>(config));
        buffers[0] = descriptor;
        buffers[1] = address;
        acExit();
    }
    srvExit();
    return result;
}
