#include <3ds/types.h>
#include <3ds.h>
#include "console_identity.h"

int console_identity_read(u64 *identity) {
    /* keep the namespace fixed across regions and builds, CFG accepts 20 bits */
    static constexpr u32 application_salt = 0xb8700;
    if (!identity || R_FAILED(srvInit())) {
        return 0;
    }
    Result result = cfguInit();
    if (R_SUCCEEDED(result)) {
        result = CFGU_GenHashConsoleUnique(application_salt, identity);
        cfguExit();
    }
    srvExit();
    return R_SUCCEEDED(result);
}
