#include "../../seams.h"
#include "math_fast.h"
#include "../../state.h"

constinit static NuMC3DS_Hook math_hooks[11]{};

[[gnu::naked]] void math_fast_vec4_scale(float *out [[maybe_unused]], const float *in [[maybe_unused]],
                                         const float *scalar [[maybe_unused]]) {
    __asm__ volatile(
        "vldr    s0, [r2]\n\t"
        "vldmia  r1, {s1, s2, s3, s4}\n\t"
        "vmul.f32 s1, s1, s0\n\t"
        "vmul.f32 s2, s2, s0\n\t"
        "vmul.f32 s3, s3, s0\n\t"
        "vmul.f32 s4, s4, s0\n\t"
        "vstmia  r0, {s1, s2, s3, s4}\n\t"
        "bx      lr\n\t");
}

[[gnu::naked]] void math_fast_vec4_add(float *out [[maybe_unused]], const float *a [[maybe_unused]],
                                       const float *b [[maybe_unused]]) {
    __asm__ volatile(
        "vldmia  r1, {s0, s1, s2, s3}\n\t"
        "vldmia  r2, {s4, s5, s6, s7}\n\t"
        "vadd.f32 s0, s0, s4\n\t"
        "vadd.f32 s1, s1, s5\n\t"
        "vadd.f32 s2, s2, s6\n\t"
        "vadd.f32 s3, s3, s7\n\t"
        "vstmia  r0, {s0, s1, s2, s3}\n\t"
        "bx      lr\n\t");
}

[[gnu::naked]] void math_fast_matrix_copy_4x4(float *dst [[maybe_unused]], const float *src [[maybe_unused]]) {
    __asm__ volatile(
        "vldmia  r1, {s0, s1, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11, s12, s13, s14, s15}\n\t"
        "vstmia  r0, {s0, s1, s2, s3, s4, s5, s6, s7, s8, s9, s10, s11, s12, s13, s14, s15}\n\t"
        "bx      lr\n\t");
}

[[gnu::naked]] float math_fast_floorf(float x [[maybe_unused]]) {
    __asm__ volatile(
        "vmov    r0, s0\n\t"
        "lsls    r1, r0, #1\n\t"
        "bxeq    lr\n\t"
        "lsr     r1, r1, #24\n\t"
        "cmp     r1, #150\n\t"
        "bxge    lr\n\t"
        "cmp     r1, #127\n\t"
        "blt     1f\n\t"
        "vcvt.s32.f32 s1, s0\n\t"
        "vcvt.f32.s32 s1, s1\n\t"
        "vcmpe.f32    s0, s1\n\t"
        "vmrs    apsr_nzcv, fpscr\n\t"
        "vmov.f32 s0, s1\n\t"
        "bxge    lr\n\t"
        "vldr    s1, 2f\n\t"
        "vsub.f32 s0, s0, s1\n\t"
        "bx      lr\n\t"
        "1:\n\t"
        "cmp     r0, #0\n\t"
        "vldrlt  s0, 3f\n\t"
        "vldrge  s0, 4f\n\t"
        "bx      lr\n\t"
        ".align 2\n\t"
        "2: .float 1.0\n\t"
        "3: .float -1.0\n\t"
        "4: .float 0.0\n\t");
}

[[gnu::naked]] float math_fast_ceilf(float x [[maybe_unused]]) {
    __asm__ volatile(
        "vmov    r0, s0\n\t"
        "lsls    r1, r0, #1\n\t"
        "bxeq    lr\n\t"
        "lsr     r1, r1, #24\n\t"
        "cmp     r1, #150\n\t"
        "bxge    lr\n\t"
        "cmp     r1, #127\n\t"
        "blt     1f\n\t"
        "vcvt.s32.f32 s1, s0\n\t"
        "vcvt.f32.s32 s1, s1\n\t"
        "vcmpe.f32    s0, s1\n\t"
        "vmrs    apsr_nzcv, fpscr\n\t"
        "vmov.f32 s0, s1\n\t"
        "bxle    lr\n\t"
        "vldr    s1, 2f\n\t"
        "vadd.f32 s0, s0, s1\n\t"
        "bx      lr\n\t"
        "1:\n\t"
        "cmp     r0, #0\n\t"
        "vldrgt  s0, 2f\n\t"
        "vldrle  s0, 3f\n\t"
        "bx      lr\n\t"
        ".align 2\n\t"
        "2: .float 1.0\n\t"
        "3: .float -0.0\n\t");
}

[[gnu::naked]] int math_fast_spheres_intersect(float x1 [[maybe_unused]], float y1 [[maybe_unused]],
                                               float z1 [[maybe_unused]], float r1 [[maybe_unused]],
                                               float x2 [[maybe_unused]], float y2 [[maybe_unused]],
                                               float z2 [[maybe_unused]], float r2 [[maybe_unused]]) {
    __asm__ volatile(
        "vadd.f32 s7, s3, s7\n\t"
        "vldr     s3, 1f\n\t"
        "vsub.f32 s0, s0, s4\n\t"
        "vsub.f32 s1, s1, s5\n\t"
        "vsub.f32 s2, s2, s6\n\t"
        "vadd.f32 s7, s7, s3\n\t"
        "vcmpe.f32 s7, #0.0\n\t"
        "vmrs    apsr_nzcv, fpscr\n\t"
        "movlt   r0, #0\n\t"
        "bxlt    lr\n\t"
        "vmul.f32 s4, s0, s0\n\t"
        "vmla.f32 s4, s1, s1\n\t"
        "vmla.f32 s4, s2, s2\n\t"
        "vmul.f32 s7, s7, s7\n\t"
        "vcmpe.f32 s4, s7\n\t"
        "vmrs    apsr_nzcv, fpscr\n\t"
        "movle   r0, #1\n\t"
        "movgt   r0, #0\n\t"
        "bx      lr\n\t"
        ".align 2\n\t"
        "1: .float 0.6\n\t");
}

static constexpr float PI_F = 3.14159265358979323846f;
static constexpr float PI_2_F = 1.57079632679489661923f;

static inline float fabsf_fast(float x) {
    float res;
    __asm__("vabs.f32 %0, %1" : "=t"(res) : "t"(x));
    return res;
}

[[gnu::used, gnu::noinline]] static float atan2_value(float y, float x) asm("atan2_value");
[[gnu::used, gnu::noinline]] static float atan2_value(float y, float x) {
    float angle;
    if (x == 0.0f) {
        if (y > 0.0f) {
            angle = PI_2_F;
        } else if (y < 0.0f) {
            angle = -PI_2_F;
        } else {
            angle = 0.0f;
        }
    } else if (y == 0.0f) {
        angle = (x > 0.0f) ? 0.0f : PI_F;
    } else {
        float ay = fabsf_fast(y);
        float ax = fabsf_fast(x);
        float t;

        if (ay <= ax) {
            t = ay / ax;
            float t2 = t * t;
            float poly = 0.99900000f + t2 * (-0.33000000f + t2 * (0.17053406f + t2 * (-0.05413589f)));
            angle = t * poly;
        } else {
            t = ax / ay;
            float t2 = t * t;
            float poly = 0.99900000f + t2 * (-0.33000000f + t2 * (0.17053406f + t2 * (-0.05413589f)));
            angle = PI_2_F - t * poly;
        }

        if (x < 0.0f) {
            angle = PI_F - angle;
        }
        if (y < 0.0f) {
            angle = -angle;
        }
    }

    return angle;
}

/* entry s0/s1 are y/x, return the native float in s0 and its bits in r0 */
[[gnu::naked]] float math_fast_atan2f(float y [[maybe_unused]], float x [[maybe_unused]]) {
    __asm__ volatile(
        "push {r4, lr}\n"
        "bl atan2_value\n"
        "vmov r0, s0\n"
        "pop {r4, pc}\n");
}

[[gnu::naked]] float math_fast_roundf(float x [[maybe_unused]]) {
    __asm__ volatile(
        "vmov        r1, s0\n\t"
        "lsls        r2, r1, #1\n\t"
        "beq         1f\n\t"

        "lsr         r2, r2, #24\n\t"
        "cmp         r2, #150\n\t"
        "bge         2f\n\t"

        "vcmpe.f32   s0, #0.0\n\t"
        "vmrs        apsr_nzcv, fpscr\n\t"
        "vldrge.f32  s1, 3f\n\t"
        "vldrlt.f32  s1, 4f\n\t"
        "vadd.f32    s0, s0, s1\n\t"
        "vcvt.s32.f32 s0, s0\n\t"
        "vcvt.f32.s32 s0, s0\n\t"

        "vmov        r0, s0\n\t"
        "cmp         r0, #0\n\t"
        "andeq       r3, r1, #0x80000000\n\t"
        "orreq       r0, r0, r3\n\t"
        "vmoveq      s0, r0\n\t"
        "bx          lr\n\t"

        "1:\n\t"
        "mov         r0, r1\n\t"
        "bx          lr\n\t"

        "2:\n\t"
        "vmov        r0, s0\n\t"
        "bx          lr\n\t"

        ".align 2\n\t"
        "3: .float 0.5\n\t"
        "4: .float -0.5\n\t");
}

[[gnu::naked]] float math_fast_fmodf(float x [[maybe_unused]], float y [[maybe_unused]]) {
    __asm__ volatile(
        "vcmpe.f32   s1, #0.0\n\t"
        "vmrs        apsr_nzcv, fpscr\n\t"
        "beq         1f\n\t"

        "vcmpe.f32   s0, #0.0\n\t"
        "vmrs        apsr_nzcv, fpscr\n\t"
        "beq         2f\n\t"

        "vmov        r3, s0\n\t"

        "vcvt.f64.f32 d5, s0\n\t"
        "vcvt.f64.f32 d7, s1\n\t"
        "vdiv.f64     d6, d5, d7\n\t"
        "vcvt.s32.f64 s12, d6\n\t"
        "vcvt.f64.s32 d6, s12\n\t"
        "vmls.f64     d5, d6, d7\n\t"
        "vcvt.f32.f64 s0, d5\n\t"

        "vcmpe.f32    s0, #0.0\n\t"
        "vmrs         apsr_nzcv, fpscr\n\t"
        "bne          2f\n\t"

        "and          r3, r3, #0x80000000\n\t"
        "vmov         r0, s0\n\t"
        "orr          r0, r0, r3\n\t"
        "vmov         s0, r0\n\t"
        "bx           lr\n\t"

        "1:\n\t"
        "vldr.f32     s0, 3f\n\t"
        "2:\n\t"
        "vmov         r0, s0\n\t"
        "bx           lr\n\t"

        ".align 2\n\t"
        "3: .float 0.0\n\t");
}

[[gnu::naked]] void math_fast_vec3_from_blockpos(float *dst [[maybe_unused]], const int *src [[maybe_unused]]) {
    __asm__ volatile(
        "vldmia r1, {s0, s1, s2}\n\t"
        "vcvt.f32.s32 s0, s0\n\t"
        "vcvt.f32.s32 s1, s1\n\t"
        "vcvt.f32.s32 s2, s2\n\t"
        "vstmia r0, {s0, s1, s2}\n\t"
        "bx     lr\n\t");
}

/* 4x4 matrix mul, column major: out[c] = ((a0 * b[c][0] + a1 * b[c][1]) + a2 * b[c][2]) + a3 * b[c][3], same order
   as the game's vec4_scale/vec4_add calls so it's bit identical. game copies inputs first so out can alias a or b,
   hence staging on the stack */
[[gnu::naked]] void math_fast_matrix_multiply_4x4(float *out [[maybe_unused]], const float *a [[maybe_unused]],
                                                  const float *b [[maybe_unused]]) {
    __asm__ volatile(
        "vpush   {d8-d15}\n\t"
        "sub     sp, sp, #64\n\t"
        "vldmia  r1, {s16-s31}\n\t"
        "mov     r3, sp\n\t"
        "mov     r12, #4\n\t"
        "1:\n\t"
        "vldmia  r2!, {s0-s3}\n\t"
        "vmul.f32 s4, s16, s0\n\t"
        "vmul.f32 s5, s17, s0\n\t"
        "vmul.f32 s6, s18, s0\n\t"
        "vmul.f32 s7, s19, s0\n\t"
        "vmul.f32 s8, s20, s1\n\t"
        "vmul.f32 s9, s21, s1\n\t"
        "vmul.f32 s10, s22, s1\n\t"
        "vmul.f32 s11, s23, s1\n\t"
        "vadd.f32 s4, s4, s8\n\t"
        "vadd.f32 s5, s5, s9\n\t"
        "vadd.f32 s6, s6, s10\n\t"
        "vadd.f32 s7, s7, s11\n\t"
        "vmul.f32 s8, s24, s2\n\t"
        "vmul.f32 s9, s25, s2\n\t"
        "vmul.f32 s10, s26, s2\n\t"
        "vmul.f32 s11, s27, s2\n\t"
        "vadd.f32 s4, s4, s8\n\t"
        "vadd.f32 s5, s5, s9\n\t"
        "vadd.f32 s6, s6, s10\n\t"
        "vadd.f32 s7, s7, s11\n\t"
        "vmul.f32 s8, s28, s3\n\t"
        "vmul.f32 s9, s29, s3\n\t"
        "vmul.f32 s10, s30, s3\n\t"
        "vmul.f32 s11, s31, s3\n\t"
        "vadd.f32 s4, s4, s8\n\t"
        "vadd.f32 s5, s5, s9\n\t"
        "vadd.f32 s6, s6, s10\n\t"
        "vadd.f32 s7, s7, s11\n\t"
        "vstmia  r3!, {s4-s7}\n\t"
        "subs    r12, r12, #1\n\t"
        "bne     1b\n\t"
        "vldmia  sp, {s0-s15}\n\t"
        "vstmia  r0, {s0-s15}\n\t"
        "add     sp, sp, #64\n\t"
        "vpop    {d8-d15}\n\t"
        "bx      lr\n\t");
}

int math_fast_install_hooks() {
    static const u32 targets[11] = {
        SEAM_Vec4_scale,               /* vec4_scale (244 callers) */
        SEAM_Vec4_add,                 /* vec4_add (102 callers) */
        SEAM_gstd_truncf,              /* floorf (49 callers) */
        SEAM_gstd_ceilf_copy_0074f1b0, /* ceilf (33 callers) */
        SEAM_Matrix_copy4x4,           /* matrix_copy_4x4 (40 callers) */
        SEAM_Math_spheresIntersect,
        SEAM_gstd_atan2f,       /* atan2f (75 callers, entity look/facing/angles) */
        SEAM_gstd_roundf,       /* roundf (75 callers) */
        SEAM_gstd_fmodf,        /* fmodf (70 callers) */
        SEAM_BlockPos_ctor_Vec3, /* vec3_from_blockpos (512 callers) */
        SEAM_Matrix_multiply4x4  /* matrix_multiply_4x4 (11 callers, incl, ShaderConstants::updateMatrices) */
    };
    static const u32 expected[11][2] = {
        {0xECD10A04u, 0xED920A00u}, {0xEDD23A00u, 0xED923A01u}, {0xEE100A10u, 0xE1A01080u}, {0xEE100A10u, 0xE1A01080u},
        {0xE5912000u, 0xE5802000u}, {0xEE713AA3u, 0xEE701A42u}, {0xEE100A10u, 0xEE101A90u}, {0xE92D4010u, 0xED2D8B02u},
        {0xE92D4010u, 0xE59F10C4u}, {0xED910A00u, 0xEEB80AC0u}, {0xE92D4070u, 0xE24DDD05u}};
    u32 replacements[11];

    replacements[0] = reinterpret_cast<u32>(math_fast_vec4_scale);
    replacements[1] = reinterpret_cast<u32>(math_fast_vec4_add);
    replacements[2] = reinterpret_cast<u32>(math_fast_floorf);
    replacements[3] = reinterpret_cast<u32>(math_fast_ceilf);
    replacements[4] = reinterpret_cast<u32>(math_fast_matrix_copy_4x4);
    replacements[5] = reinterpret_cast<u32>(math_fast_spheres_intersect);
    replacements[6] = reinterpret_cast<u32>(math_fast_atan2f);
    replacements[7] = reinterpret_cast<u32>(math_fast_roundf);
    replacements[8] = reinterpret_cast<u32>(math_fast_fmodf);
    replacements[9] = reinterpret_cast<u32>(math_fast_vec3_from_blockpos);
    replacements[10] = reinterpret_cast<u32>(math_fast_matrix_multiply_4x4);

    for (u32 i = 0; i < 11u; i++) {
        math_hooks[i].target = targets[i];
        math_hooks[i].replacement = replacements[i];
        math_hooks[i].expected[0] = expected[i][0];
        math_hooks[i].expected[1] = expected[i][1];
        if (s->host.install_hook(&math_hooks[i])) {
            return -90 - static_cast<int>(i);
        }
    }
    return 0;
}
