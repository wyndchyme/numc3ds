#include "../../seams.h"
#include "tessellator_fast.h"
#include "../../hook_manager.h"
#include "../../state.h"

enum {
    TESSELLATOR_COLOR_DISABLED = 0xD0,
};

enum {
    TESSELLATOR_COLOR_ABGR = 0x80,
    TESSELLATOR_ATTRIBUTES = 0x34,
    TESSELLATOR_TEXTURE_COORDINATES = 0x68,
};

/* tessellator::vertex (0x001B2444) state */
enum {
    TESSELLATOR_VERTEX_STRIDE = 0x38,
    TESSELLATOR_VERTEX_CURSOR = 0x3C,
    TESSELLATOR_ORIGIN = 0x44,
    TESSELLATOR_POSITION_SCALE = 0x50,
    TESSELLATOR_AXIS_SCALE = 0x5C,
    TESSELLATOR_INDEX_MODE = 0x88,
    TESSELLATOR_TRANSFORM_ENABLED = 0x8C,
    TESSELLATOR_TRANSFORM = 0x90,
    TESSELLATOR_VERTEX_COUNT = 0xE4,
    TESSELLATOR_INDEX_LISTS = 0xEC,
    TESSELLATOR_VERTEX_LIMIT = 0xF0,
    TESSELLATOR_INDEX_GROUP = 0xFC,
    TESSELLATOR_VERTEX_DATA = 0x110,
    TESSELLATOR_VERTEX_BYTES = 0x114,
    TESSELLATOR_VERTEX_CAPACITY = 0x118,
    VERTEX_FORMAT_COLOR_TWO_UVS = 0x1B,
    INDEX_LIST_FIRST = 0x10,
    QUAD_INDEX_MODE = 6,
    NO_INDEX_GROUP = -1,
};

/* one growable index buffer in the list array at TESSELLATOR_INDEX_LISTS + 0x10 */
struct TessellatorIndexList {
    u8 *data;
    u32 size;
    u32 capacity;
    u32 alignment;
};

static_assert(sizeof(TessellatorIndexList) == 0x10);
static_assert(offsetof(TessellatorIndexList, capacity) == 0x08);

template <typename T> static inline T &tessellator_field(u8 *tess, u32 offset) {
    return *reinterpret_cast<T *>(tess + offset);
}

using TessellatorVertexFn = void (*)(u8 *, float, float, float);
using TessellatorWriterFn = void (*)(u8 *);

constinit static NuMC3DS_Hook tess_hooks[7]{};
constinit static NuMC3DS_Hook vertex_hook{};

/* function entry r0/r1 are tessellator/ABGR color, return through lr,
   clobbering r2 and flags, callee-saved registers and SP remain intact */
[[gnu::naked]] static void tessellator_color_abgr_fast() {
    __asm__ volatile(
        "ldrb r2, [r0, #0xd0]\n\t"
        "cmp  r2, #0\n\t"
        "bxne lr\n\t"
        "str  r1, [r0, #0x80]\n\t"
        "ldr  r2, [r0, #0x34]\n\t"
        "orr  r2, r2, #2\n\t"
        "str  r2, [r0, #0x34]\n\t"
        "bx   lr\n\t");
}

static inline u32 pack_floats_abgr(float r, float g, float b, float a) {
    float scale = 255.0f;
    u32 ir = static_cast<u32>(r * scale);
    u32 ig = static_cast<u32>(g * scale);
    u32 ib = static_cast<u32>(b * scale);
    u32 ia = static_cast<u32>(a * scale);
    return (ir & 0xFFu) | ((ig & 0xFFu) << 8) | ((ib & 0xFFu) << 16) | ((ia & 0xFFu) << 24);
}

static void tessellator_color_rgba_fast(u8 *tess, float r, float g, float b, float a) {
    if (!tess[TESSELLATOR_COLOR_DISABLED]) {
        *reinterpret_cast<u32 *>(tess + TESSELLATOR_COLOR_ABGR) = pack_floats_abgr(r, g, b, a);
        *reinterpret_cast<u32 *>(tess + TESSELLATOR_ATTRIBUTES) |= 2u;
    }
}

static void tessellator_color_float_fast(u8 *tess, const float *color) {
    if (!tess[TESSELLATOR_COLOR_DISABLED]) {
        *reinterpret_cast<u32 *>(tess + TESSELLATOR_COLOR_ABGR) =
            pack_floats_abgr(color[0], color[1], color[2], color[3]);
        *reinterpret_cast<u32 *>(tess + TESSELLATOR_ATTRIBUTES) |= 2u;
    }
}

static inline float clamp_0_1(float v) {
    if (v > 1.0f) {
        return 1.0f;
    }
    if (!(v > 0.0f)) {
        return 0.0f;
    }
    return v;
}

static void tessellator_tex_fast(u8 *tess, const float *uv, int unit) {
    float *dst = reinterpret_cast<float *>(tess + TESSELLATOR_TEXTURE_COORDINATES + (unit << 3));
    dst[0] = clamp_0_1(uv[0]);
    dst[1] = clamp_0_1(uv[1]);
    *reinterpret_cast<u32 *>(tess + TESSELLATOR_ATTRIBUTES) |= (1u << (unit + 3));
}

/* UV conversion matches native ceilf + saturating vcvt.u32: truncate, round up if value > truncated, unless it
   saturated. native ceilf adds 1e30 to anything w/ exponent below 23, so the same vadd gives the same FPSCR inexact flag
   
   r0 = tessellator on entry. emits format 27 attribs and advances its cursor
   clobbers r1/r2, s0-s7, flags. keeps r4-r11/d8-d15/SP */
[[gnu::naked]] static void tessellator_format27_fast() {
    __asm__ volatile(
        "ldr     r1, [r0, #0x3c]\n\t"
        "ldr     r2, [r0, #0x80]\n\t"
        "str     r2, [r1]\n\t"
        "add     r2, r1, #12\n\t"
        "str     r2, [r0, #0x3c]\n\t"

        "add     r2, r0, #0x68\n\t"
        "vldmia  r2, {s0, s1, s2, s3}\n\t"
        /* s16-s31 belong to the caller under the game's hard-float ABI */
        "vldr    s6, 1f\n\t"
        "vldr    s7, 2f\n\t"

        "vmul.f32 s0, s0, s6\n\t"
        "vmul.f32 s1, s1, s6\n\t"
        "vmul.f32 s2, s2, s6\n\t"
        "vmul.f32 s3, s3, s6\n\t"

        /* UV0.u */
        "vmov         r2, s0\n\t"
        "lsl          r2, r2, #1\n\t"
        "cmp          r2, #0x96000000\n\t"
        "vaddlo.f32   s5, s0, s7\n\t"
        "vcvt.u32.f32 s4, s0\n\t"
        "vmov         r2, s4\n\t"
        "cmn          r2, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s0, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r2, r2, #1\n\t"
        "strh         r2, [r1, #4]\n\t"

        /* UV0.v */
        "vmov         r2, s1\n\t"
        "lsl          r2, r2, #1\n\t"
        "cmp          r2, #0x96000000\n\t"
        "vaddlo.f32   s5, s1, s7\n\t"
        "vcvt.u32.f32 s4, s1\n\t"
        "vmov         r2, s4\n\t"
        "cmn          r2, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s1, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r2, r2, #1\n\t"
        "strh         r2, [r1, #6]\n\t"

        /* UV1.u */
        "vmov         r2, s2\n\t"
        "lsl          r2, r2, #1\n\t"
        "cmp          r2, #0x96000000\n\t"
        "vaddlo.f32   s5, s2, s7\n\t"
        "vcvt.u32.f32 s4, s2\n\t"
        "vmov         r2, s4\n\t"
        "cmn          r2, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s2, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r2, r2, #1\n\t"
        "strh         r2, [r1, #8]\n\t"

        /* UV1.v */
        "vmov         r2, s3\n\t"
        "lsl          r2, r2, #1\n\t"
        "cmp          r2, #0x96000000\n\t"
        "vaddlo.f32   s5, s3, s7\n\t"
        "vcvt.u32.f32 s4, s3\n\t"
        "vmov         r2, s4\n\t"
        "cmn          r2, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s3, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r2, r2, #1\n\t"
        "strh         r2, [r1, #10]\n\t"

        "bx      lr\n\t"
        ".align 2\n\t"
        "1: .float 65535.0\n\t"
        "2: .word 0x7149F2CA\n\t");
}

/* native VertexUVFloats entry: 0x001B300C */

/* function entry r0 is tessellator, s0-s2 are position, and s3/s4
   are UV, tail-call vertex with clamped UV stored in tessellator, Clobbers r1/r2,
   s3-s6, and flags, preserving the native callee-saved registers and SP */
[[gnu::naked]] static void tessellator_vertex_uv_floats_fast() {
    __asm__ volatile(
        /* positive floats compare correctly as integers, and most atlas UVs already fit, so this skips four VFP
           comparisons and FPSCR transfers per vertex */
        "ldr         r2, 2f\n\t"
        "vmov        r1, s3\n\t"
        "cmp         r1, r2\n\t"
        "bhi         3f\n\t"
        "vmov        r1, s4\n\t"
        "cmp         r1, r2\n\t"
        "bls         4f\n\t"
        "3:\n\t"
        "vldr.f32    s5, 1f\n\t"
        "vldr.f32    s6, 2f\n\t"

        /* clamp u (s3) to [0.0, 1.0] */
        "vcmpe.f32   s3, s5\n\t"
        "vmrs        apsr_nzcv, fpscr\n\t"
        "vmovlt.f32  s3, s5\n\t"
        "vcmpe.f32   s3, s6\n\t"
        "vmrs        apsr_nzcv, fpscr\n\t"
        "vmovgt.f32  s3, s6\n\t"

        /* clamp v (s4) to [0.0, 1.0] */
        "vcmpe.f32   s4, s5\n\t"
        "vmrs        apsr_nzcv, fpscr\n\t"
        "vmovlt.f32  s4, s5\n\t"
        "vcmpe.f32   s4, s6\n\t"
        "vmrs        apsr_nzcv, fpscr\n\t"
        "vmovgt.f32  s4, s6\n\t"

        "4:\n\t"
        "add         r1, r0, #0x68\n\t"
        "vstmia      r1, {s3, s4}\n\t"

        /* flags |= 8 */
        "ldr         r1, [r0, #0x34]\n\t"
        "orr         r1, r1, #8\n\t"
        "str         r1, [r0, #0x34]\n\t"

        /* tail jump to Tessellator::vertex(x, y, z) at 0x001B2444 */
        "ldr         pc, 5f\n\t"
        ".align 2\n\t"
        "1: .float 0.0\n\t"
        "2: .float 1.0\n\t"
        "5: .word  " NUMC3DS_SEAM_ASM(SEAM_Tessellator_vertex) "\n\t");
}

/* native generic format handler: 0x001B0DFC */

/* function entry r0 is tessellator, emit enabled attributes and
   advance its cursor, Clobbers r1-r3, s0-s7, and flags, preserve r4-r11/d8-d15/SP */
[[gnu::naked]] static void tessellator_fallback_format_fast() {
    __asm__ volatile(
        "ldr     r1, [r0, #0x3c]\n\t"
        "ldrb    r2, [r0, #0x34]\n\t"
        "vldr    s6, 1f\n\t"
        "vldr    s7, 5f\n\t"

        /* bit 1 (0x2): Color 0 */
        "tst     r2, #2\n\t"
        "ldrne   r3, [r0, #0x80]\n\t"
        "strne   r3, [r1], #4\n\t"

        /* bit 2 (0x4): Color 1 / Normal */
        "tst     r2, #4\n\t"
        "ldrne   r3, [r0, #0x84]\n\t"
        "strne   r3, [r1], #4\n\t"

        /* bit 3 (0x8): UV0 */
        "tst     r2, #8\n\t"
        "beq     2f\n\t"
        "vldr    s0, [r0, #0x68]\n\t"
        "vldr    s1, [r0, #0x6c]\n\t"
        "vmul.f32 s0, s0, s6\n\t"
        "vmul.f32 s1, s1, s6\n\t"

        "vmov         r3, s0\n\t"
        "lsl          r3, r3, #1\n\t"
        "cmp          r3, #0x96000000\n\t"
        "vaddlo.f32   s5, s0, s7\n\t"
        "vcvt.u32.f32 s4, s0\n\t"
        "vmov         r3, s4\n\t"
        "cmn          r3, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s0, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r3, r3, #1\n\t"
        "strh         r3, [r1], #2\n\t"

        "vmov         r3, s1\n\t"
        "lsl          r3, r3, #1\n\t"
        "cmp          r3, #0x96000000\n\t"
        "vaddlo.f32   s5, s1, s7\n\t"
        "vcvt.u32.f32 s4, s1\n\t"
        "vmov         r3, s4\n\t"
        "cmn          r3, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s1, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r3, r3, #1\n\t"
        "strh         r3, [r1], #2\n\t"

        "2:\n\t"
        /* bit 4 (0x10): UV1 */
        "tst     r2, #16\n\t"
        "beq     3f\n\t"
        "vldr    s0, [r0, #0x70]\n\t"
        "vldr    s1, [r0, #0x74]\n\t"
        "vmul.f32 s0, s0, s6\n\t"
        "vmul.f32 s1, s1, s6\n\t"

        "vmov         r3, s0\n\t"
        "lsl          r3, r3, #1\n\t"
        "cmp          r3, #0x96000000\n\t"
        "vaddlo.f32   s5, s0, s7\n\t"
        "vcvt.u32.f32 s4, s0\n\t"
        "vmov         r3, s4\n\t"
        "cmn          r3, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s0, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r3, r3, #1\n\t"
        "strh         r3, [r1], #2\n\t"

        "vmov         r3, s1\n\t"
        "lsl          r3, r3, #1\n\t"
        "cmp          r3, #0x96000000\n\t"
        "vaddlo.f32   s5, s1, s7\n\t"
        "vcvt.u32.f32 s4, s1\n\t"
        "vmov         r3, s4\n\t"
        "cmn          r3, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s1, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r3, r3, #1\n\t"
        "strh         r3, [r1], #2\n\t"

        "3:\n\t"
        /* bit 5 (0x20): UV2 */
        "tst     r2, #32\n\t"
        "beq     4f\n\t"
        "vldr    s0, [r0, #0x78]\n\t"
        "vldr    s1, [r0, #0x7c]\n\t"
        "vmul.f32 s0, s0, s6\n\t"
        "vmul.f32 s1, s1, s6\n\t"

        "vmov         r3, s0\n\t"
        "lsl          r3, r3, #1\n\t"
        "cmp          r3, #0x96000000\n\t"
        "vaddlo.f32   s5, s0, s7\n\t"
        "vcvt.u32.f32 s4, s0\n\t"
        "vmov         r3, s4\n\t"
        "cmn          r3, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s0, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r3, r3, #1\n\t"
        "strh         r3, [r1], #2\n\t"

        "vmov         r3, s1\n\t"
        "lsl          r3, r3, #1\n\t"
        "cmp          r3, #0x96000000\n\t"
        "vaddlo.f32   s5, s1, s7\n\t"
        "vcvt.u32.f32 s4, s1\n\t"
        "vmov         r3, s4\n\t"
        "cmn          r3, #1\n\t"
        "vcvtne.f32.u32 s5, s4\n\t"
        "vcmpene.f32  s1, s5\n\t"
        "vmrsne       apsr_nzcv, fpscr\n\t"
        "addgt        r3, r3, #1\n\t"
        "strh         r3, [r1], #2\n\t"

        "4:\n\t"
        "str     r1, [r0, #0x3c]\n\t"
        "bx      lr\n\t"

        ".align 2\n\t"
        "1: .float 65535.0\n\t"
        "5: .word 0x7149F2CA\n\t");
}

/* VFP returns the first NaN operand, so the transform keeps the native vmul/vmla operand order and the multiply by
   1.0f, compiler arithmetic may reorder commutative operands */
static inline float vfp_mul(float first, float second) {
    float result;
    __asm__("vmul.f32 %0, %1, %2" : "=t"(result) : "t"(first), "t"(second));
    return result;
}

static inline float vfp_mla(float accumulator, float first, float second) {
    __asm__("vmla.f32 %0, %1, %2" : "+t"(accumulator) : "t"(first), "t"(second));
    return accumulator;
}

/* native Tessellator::vertex for vertices that fit the current vertex and quad index buffers, the native function
   runs whenever a buffer must grow or the vertex limit is reached; this path changes no state before that choice */
static void tessellator_vertex_fast(u8 *tess, float x, float y, float z) {
    const u32 count = tessellator_field<u32>(tess, TESSELLATOR_VERTEX_COUNT);
    const u32 used = tessellator_field<u32>(tess, TESSELLATOR_VERTEX_BYTES);
    const u32 vertex_end = used + tessellator_field<u32>(tess, TESSELLATOR_VERTEX_STRIDE);
    if (count == tessellator_field<u32>(tess, TESSELLATOR_VERTEX_LIMIT) ||
        !tessellator_field<u8 *>(tess, TESSELLATOR_VERTEX_CURSOR) ||
        tessellator_field<u32>(tess, TESSELLATOR_VERTEX_CAPACITY) < vertex_end) {
        reinterpret_cast<TessellatorVertexFn>(vertex_hook.trampoline)(tess, x, y, z);
        return;
    }
    TessellatorIndexList *quad = nullptr;
    u8 *lists = tessellator_field<u8 *>(tess, TESSELLATOR_INDEX_LISTS);
    if (!((count + 1) & 3u) && lists && tessellator_field<s8>(tess, TESSELLATOR_INDEX_GROUP) != NO_INDEX_GROUP) {
        quad = reinterpret_cast<TessellatorIndexList *>(
            lists + tessellator_field<u32>(tess, TESSELLATOR_INDEX_MODE) * sizeof(TessellatorIndexList) +
            INDEX_LIST_FIRST);
        if (quad->capacity < quad->size + 6 * sizeof(u16)) {
            reinterpret_cast<TessellatorVertexFn>(vertex_hook.trampoline)(tess, x, y, z);
            return;
        }
    }

    u8 *vertex = tessellator_field<u8 *>(tess, TESSELLATOR_VERTEX_DATA) + used;
    tessellator_field<u32>(tess, TESSELLATOR_VERTEX_BYTES) = vertex_end;
    if (tess[TESSELLATOR_TRANSFORM_ENABLED]) {
        const float *m = reinterpret_cast<const float *>(tess + TESSELLATOR_TRANSFORM);
        const float one = 1.0f;
        const float tx = vfp_mla(vfp_mla(vfp_mla(vfp_mul(m[0], x), m[4], y), m[8], z), m[12], one);
        const float ty = vfp_mla(vfp_mla(vfp_mla(vfp_mul(m[1], x), m[5], y), m[9], z), m[13], one);
        const float tz = vfp_mla(vfp_mla(vfp_mla(vfp_mul(m[2], x), m[6], y), m[10], z), m[14], one);
        x = tx;
        y = ty;
        z = tz;
    }
    const float *origin = reinterpret_cast<const float *>(tess + TESSELLATOR_ORIGIN);
    const float *axis_scale = reinterpret_cast<const float *>(tess + TESSELLATOR_AXIS_SCALE);
    const float scale = tessellator_field<float>(tess, TESSELLATOR_POSITION_SCALE);
    float *position = reinterpret_cast<float *>(vertex);
    position[0] = vfp_mul(vfp_mla(origin[0], x, scale), axis_scale[0]);
    position[1] = vfp_mul(vfp_mla(origin[1], y, scale), axis_scale[1]);
    position[2] = vfp_mla(origin[2], z, scale);
    tessellator_field<u8 *>(tess, TESSELLATOR_VERTEX_CURSOR) = vertex + 3 * sizeof(float);

    const u32 writer = tessellator_field<u32>(tess, TESSELLATOR_ATTRIBUTES) == VERTEX_FORMAT_COLOR_TWO_UVS
                           ? SEAM_Tessellator_writeColorAndPackedUVs
                           : SEAM_Tessellator_writeFallbackFormat;
    reinterpret_cast<TessellatorWriterFn>(writer)(tess);

    const u32 next = count + 1;
    tessellator_field<u32>(tess, TESSELLATOR_VERTEX_COUNT) = next;
    if (next & 3u) {
        return;
    }
    if (quad) {
        u16 *indices = reinterpret_cast<u16 *>(quad->data + quad->size);
        quad->size += 6 * sizeof(u16);
        const u16 last = static_cast<u16>(next);
        indices[0] = static_cast<u16>(last - 3);
        indices[1] = static_cast<u16>(last - 2);
        indices[2] = static_cast<u16>(last - 4);
        indices[3] = static_cast<u16>(last - 4);
        indices[4] = static_cast<u16>(last - 2);
        indices[5] = static_cast<u16>(last - 1);
    }
    tessellator_field<u32>(tess, TESSELLATOR_INDEX_MODE) = QUAD_INDEX_MODE;
}

int tessellator_fast_install_hooks() {
    static const u32 targets[7] = {SEAM_Tessellator_colorABGR,
                                   SEAM_Tessellator_colorRGBAFloats,
                                   SEAM_Tessellator_color,
                                   SEAM_Tessellator_tex,                    /* tex coord clamp */
                                   SEAM_Tessellator_writeColorAndPackedUVs, /* format 27 vertex pack */
                                   SEAM_Tessellator_vertexUVFloats,         /* vertexUVFloats (1,008 callers) */
                                   SEAM_Tessellator_writeFallbackFormat};
    static const u32 expected[7][2] = {
        {0xE92D4010u, 0xE1A04000u}, {0xED9F2A2Fu, 0xE92D4010u}, {0xE92D4010u, 0xED9F0A32u}, {0xE92D4030u, 0xE1A04000u},
        {0xE92D4070u, 0xE1A04000u}, {0xE92D4010u, 0xE1A04000u}, {0xE92D4070u, 0xE1A04000u}};
    u32 replacements[7];

    replacements[0] = reinterpret_cast<u32>(tessellator_color_abgr_fast);
    replacements[1] = reinterpret_cast<u32>(tessellator_color_rgba_fast);
    replacements[2] = reinterpret_cast<u32>(tessellator_color_float_fast);
    replacements[3] = reinterpret_cast<u32>(tessellator_tex_fast);
    replacements[4] = reinterpret_cast<u32>(tessellator_format27_fast);
    replacements[5] = reinterpret_cast<u32>(tessellator_vertex_uv_floats_fast);
    replacements[6] = reinterpret_cast<u32>(tessellator_fallback_format_fast);

    for (u32 i = 0; i < 7u; i++) {
        tess_hooks[i].target = targets[i];
        tess_hooks[i].replacement = replacements[i];
        tess_hooks[i].expected[0] = expected[i][0];
        tess_hooks[i].expected[1] = expected[i][1];
        if (s->host.install_hook(&tess_hooks[i])) {
            return -72 - static_cast<int>(i);
        }
    }
    if (hook_install_pair(&vertex_hook, SEAM_Tessellator_vertex, tessellator_vertex_fast, 0xE92D4070u, 0xE1A04000u)) {
        return -79;
    }
    return 0;
}
