#ifndef NUMC3DS_EXECUTABLE_MEMORY_H
#define NUMC3DS_EXECUTABLE_MEMORY_H

/* the kernel permission update invalidates translations after Luma edits the MMU */
static Result protect_executable_memory(u32 address, u32 size) {
    register u32 r0 __asm__("r0") = 0;
    register u32 r1 __asm__("r1") = CUR_PROCESS_HANDLE;
    register u32 r2 __asm__("r2");
    register u32 r3 __asm__("r3");
    register u32 r4 __asm__("r4");
    register u32 r5 __asm__("r5");

    /* ControlProcessMemory requires a real process handle */
    __asm__ volatile("svc 0x27" : "+r"(r0), "+r"(r1) : : "r2", "r3", "r12", "lr", "cc", "memory");
    if (static_cast<Result>(r0) < 0) {
        return static_cast<Result>(r0);
    }
    u32 handle = r1;
    r0 = handle;
    r1 = address & ~0xFFFu;
    r2 = 0;
    r3 = ((address + size + 0xFFFu) & ~0xFFFu) - r1;
    r4 = 6; /* MEMOP_PROT */
    r5 = 7; /* MEMPERM_READ | MEMPERM_WRITE | MEMPERM_EXECUTE */
    __asm__ volatile("svc 0x70"
                     : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3), "+r"(r4), "+r"(r5)
                     :
                     : "r12", "lr", "cc", "memory");
    Result result = static_cast<Result>(r0);
    r0 = handle;
    __asm__ volatile("svc 0x23" : "+r"(r0) : : "r1", "r2", "r3", "r12", "lr", "cc", "memory");
    return result;
}

#endif
