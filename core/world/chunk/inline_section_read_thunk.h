#ifndef NUMC3DS_INLINE_SECTION_READ_THUNK_H
#define NUMC3DS_INLINE_SECTION_READ_THUNK_H

/* stock height reads keep the original path. higher ones keep the native prefix's register effects and find the
   section via its owner. COUNT is dead on entry (first native instr overwrites it) so packed Y guards borrow it
   w/o a push. missing low sections keep native control flow. slow path temp is in an aligned, allocated stack slot */
#define NUMC3DS_SECTION_READ(NAME, CHUNK, Y, GUARD, FIRST, PREFIX, SECTION, SITE, RESUME) \
    [[gnu::naked]] static void NAME() { \
        __asm__ volatile( \
            GUARD \
            "bge 1f\n" \
            FIRST \
            "ldr pc, =%c0\n" \
            "1: sub sp, sp, #8\n" \
            "push {r0-r3, r12, lr}\n" \
            Y "\n" \
            "mov r0, " CHUNK "\n" \
            "asr r1, r1, #4\n" \
            "bl level_chunk_subchunk\n" \
            "str r0, [sp, #24]\n" \
            "pop {r0-r3, r12, lr}\n" \
            PREFIX \
            "ldr " SECTION ", [sp]\n" \
            "add sp, sp, #8\n" \
            "ldr pc, =%c1\n" \
            ".ltorg\n" : : "i"((SITE) + 8), "i"(RESUME)); \
    }

#endif
