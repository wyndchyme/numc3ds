#include "uv_fast.h"
#include "../../state.h"
#include "../../seams.h"

/* TextureUVCoordinateSet fields read by the fast paths */
struct TextureUvCoordinateSetView {
    u8 reserved00[0x4];
    const u32 *atlas;
    u8 reserved08[0xC];
    const float *bounds;
    u32 version;
};

static_assert(offsetof(TextureUvCoordinateSetView, atlas) == 0x4, "TextureUvCoordinateSetView.atlas");
static_assert(offsetof(TextureUvCoordinateSetView, bounds) == 0x14, "TextureUvCoordinateSetView.bounds");
static_assert(offsetof(TextureUvCoordinateSetView, version) == 0x18, "TextureUvCoordinateSetView.version");

enum { TEXTURE_ATLAS_VERSION_WORD = 0x88 / 4 };

constinit static NuMC3DS_Hook uv_hooks[4]{};

/* returns the cached bounds while they match the atlas version, or nullptr when the native path must refresh them */
static inline const float *current_bounds(const void *texture) {
    const TextureUvCoordinateSetView *set = static_cast<const TextureUvCoordinateSetView *>(texture);
    /* the atlas-free case uses a scalar version, as in native 0x00702154 */
    u32 version = set->atlas ? set->atlas[TEXTURE_ATLAS_VERSION_WORD]
                             : *reinterpret_cast<const u32 *>(SEAM_TextureUVCoordinateSet_defaultVersion);
    return __builtin_expect(version == set->version, 1) ? set->bounds : nullptr;
}

[[gnu::naked]] static void *texture_uv_coordinate_set_copy_fast(void *dst [[maybe_unused]],
                                                                const void *src [[maybe_unused]]) {
    __asm__ volatile(
        "mov   ip, r0\n"
        /* copy 28 bytes from src (r1) to dst (r0) */
        "ldmia r1!, {r2, r3}\n"
        "stmia ip!, {r2, r3}\n"
        "ldmia r1!, {r2, r3}\n"
        "stmia ip!, {r2, r3}\n"
        "ldmia r1!, {r2, r3}\n"
        "stmia ip!, {r2, r3}\n"
        "ldr   r2, [r1]\n"
        "str   r2, [ip], #4\n"
        /* initialize 28-byte subobject at dst+28: 24 zero bytes + 0x00000009 */
        "mov   r1, #0\n"
        "mov   r2, #0\n"
        "mov   r3, #0\n"
        "stmia ip!, {r1, r2, r3}\n"
        "stmia ip!, {r1, r2, r3}\n"
        "mov   r1, #9\n"
        "strb  r1, [ip]\n"
        "bx    lr\n");
}

static void *texture_uv_coordinate_set_copy(void *dst, const void *src) {
    u32 destination = reinterpret_cast<u32>(dst);
    u32 source = reinterpret_cast<u32>(src);
    if (source < destination + 53u && destination < source + 28u) {
        return (reinterpret_cast<void *(*)(void *, const void *)>(uv_hooks[0].trampoline))(dst, src);
    }
    return texture_uv_coordinate_set_copy_fast(dst, src);
}

static void interpolate_uvs_fast(void *renderer, void *texture, float *uv0, float *uv1, float *uv2, float *uv3) {
    const float *bounds = current_bounds(texture);
    if (__builtin_expect(!bounds, 0)) {
        goto slow;
    }

    float min_u;
    min_u = bounds[0];
    float min_v;
    min_v = bounds[1];
    float delta_u;
    delta_u = bounds[2] - min_u;
    float delta_v;
    delta_v = bounds[3] - min_v;

    uv0[0] = min_u + uv0[0] * delta_u;
    uv0[1] = min_v + uv0[1] * delta_v;
    if (uv1) {
        uv1[0] = min_u + uv1[0] * delta_u;
        uv1[1] = min_v + uv1[1] * delta_v;
    }
    if (uv2) {
        uv2[0] = min_u + uv2[0] * delta_u;
        uv2[1] = min_v + uv2[1] * delta_v;
    }
    if (uv3) {
        uv3[0] = min_u + uv3[0] * delta_u;
        uv3[1] = min_v + uv3[1] * delta_v;
    }
    return;

slow:
    reinterpret_cast<void (*)(void *, void *, float *, float *, float *, float *)>(uv_hooks[1].trampoline)(
        renderer, texture, uv0, uv1, uv2, uv3);
}

static float get_interpolated_u_fast(void *texture, float u, float base) {
    const float *bounds = current_bounds(texture);
    if (__builtin_expect(!bounds, 0)) {
        goto slow;
    }

    float min_u;
    min_u = bounds[0];
    float delta_u;
    delta_u = bounds[2] - min_u;

    if (__builtin_expect(base != 0.0f, 0)) {
        return base + u * delta_u;
    }
    return min_u + u * delta_u;

slow:
    return (reinterpret_cast<float (*)(void *, float, float)>(uv_hooks[2].trampoline))(texture, u, base);
}

static float get_interpolated_v_fast(void *texture, float v, float base) {
    const float *bounds = current_bounds(texture);
    if (__builtin_expect(!bounds, 0)) {
        goto slow;
    }

    float min_v;
    min_v = bounds[1];
    float delta_v;
    delta_v = bounds[3] - min_v;

    if (__builtin_expect(base != 0.0f, 0)) {
        return base + v * delta_v;
    }
    return min_v + v * delta_v;

slow:
    return (reinterpret_cast<float (*)(void *, float, float)>(uv_hooks[3].trampoline))(texture, v, base);
}

int uv_fast_install_hooks() {
    uv_hooks[0].target = SEAM_TextureUVCoordinateSet_copy;
    uv_hooks[0].replacement = reinterpret_cast<u32>(texture_uv_coordinate_set_copy);
    uv_hooks[0].expected[0] = 0xE92D4010u;
    uv_hooks[0].expected[1] = 0xE1A04001u;
    if (s->host.install_hook(&uv_hooks[0])) {
        return -62;
    }

    uv_hooks[1].target = SEAM_BlockTessellator_interpolateUVs;
    uv_hooks[1].replacement = reinterpret_cast<u32>(interpolate_uvs_fast);
    uv_hooks[1].expected[0] = 0xE92D41F0u;
    uv_hooks[1].expected[1] = 0xE1A04003u;
    if (s->host.install_hook(&uv_hooks[1])) {
        return -63;
    }

    uv_hooks[2].target = SEAM_TextureUVCoordinateSet_getInterpolatedU;
    uv_hooks[2].replacement = reinterpret_cast<u32>(get_interpolated_u_fast);
    uv_hooks[2].expected[0] = 0xE92D4070u;
    uv_hooks[2].expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&uv_hooks[2])) {
        return -64;
    }

    uv_hooks[3].target = SEAM_TextureUVCoordinateSet_getInterpolatedV;
    uv_hooks[3].replacement = reinterpret_cast<u32>(get_interpolated_v_fast);
    uv_hooks[3].expected[0] = 0xE92D4070u;
    uv_hooks[3].expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&uv_hooks[3])) {
        return -65;
    }

    return 0;
}
