#ifndef NUMC3DS_BOOTSTRAP_OUTPUT_H
#define NUMC3DS_BOOTSTRAP_OUTPUT_H
#include <3ds/types.h>

#ifndef NUMC3DS_BOOTSTRAP_DIAGNOSTICS
#define NUMC3DS_BOOTSTRAP_DIAGNOSTICS 0
#endif

#if NUMC3DS_BOOTSTRAP_DIAGNOSTICS
static const char msg_open[] = "NuMC3DS bootstrap: resource open failed\n";
static const char msg_size[] = "NuMC3DS bootstrap: native file size mismatch\n";
static const char msg_alloc[] = "NuMC3DS bootstrap: game heap allocation failed\n";
static const char msg_read[] = "NuMC3DS bootstrap: resource read failed\n";
static const char msg_header[] = "NuMC3DS bootstrap: invalid module header\n";
static const char msg_reloc[] = "NuMC3DS bootstrap: invalid relocation table\n";
static const char msg_rwx[] = "NuMC3DS bootstrap: executable permission failed\n";
static const char msg_entry[] = "NuMC3DS bootstrap: core initialization failed\n";
#endif

static void host_debug_string(const char *text, u32 length) {
    register const char *r0 __asm__("r0") = text;
    register u32 r1 __asm__("r1") = length;
    __asm__ volatile(
        "push {lr}\n"
        "svc 0x3D\n"
        "pop {lr}"
        :
        : "r"(r0), "r"(r1)
        : "r2", "r3", "r12", "cc", "memory");
}

#if NUMC3DS_BOOTSTRAP_DIAGNOSTICS
static void bootstrap_debug_message(const char *message) {
    u32 length = 0;
    while (message[length]) {
        ++length;
    }
    host_debug_string(message, length);
}
#define DEBUG_MESSAGE(message) bootstrap_debug_message(message)
#else
#define DEBUG_MESSAGE(message) ((void)0)
#endif

#endif
