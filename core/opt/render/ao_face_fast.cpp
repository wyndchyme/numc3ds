#include <atomic>
#include "ao_face_fast.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../../diagnostics/mesh_cost_timing.h"
#include "../../runtime/thread_identity.h"

enum {
    REGION_CACHE_SOURCE = 0xC,
    BLOCK_SOURCE_HEIGHT = 0x18,
};

/* port of CalculateBlockFaceAmbientOcclusion (0x004862A8) from disasm, every float op keeps native order/grouping
   in/out lives in the AmbientOcclusionCalculator context from InitializeBlockAmbientOcclusionContext (0x00486EA8):
     +0x00 u8  tint enabled         +0x1C region cache
     +0x01 u8  tint without shade   +0x20 BlockPos* block position
     +0x02 u8  sample the face's    +0x24 Block* block
               neighbor plane       +0x28 float tint[4]
     +0x04 float face brightness[6] +0x38 u8 (*)[8] corner light out
                                    +0x3C float (*)[8][4] corner colors out
   reads the same region cache cells through the same lazy native resolve */

struct LightPair {
    unsigned char lo, hi;
};

struct AmbientFaceColor {
    float c[4];
};

struct Pos {
    int x, y, z;
};

enum {
    CTX_TINT = 0x00,
    CTX_TINT_ONLY = 0x01,
    CTX_FACE_PLANE = 0x02,
    CTX_FACE_BRIGHTNESS = 0x04,
    CTX_CACHE = 0x1C,
    CTX_POSITION = 0x20,
    CTX_BLOCK = 0x24,
    CTX_TINT_COLOR = 0x28,
    CTX_LIGHT_OUT = 0x38,
    CTX_COLOR_OUT = 0x3C,
    CACHE_LIGHT = 0x10,
    CACHE_BLOCKS = 0xFA4, /* words */
    CACHE_SIZE = 20,
    BLOCK_ID = 0x04,
    BLOCK_FLAGS = 0x14,
    BLOCK_SHADE_FLAG = 0x20,
    BLOCK_ABOVE_EXPONENT = 0x20,
    GRAPHICS_SHAPE = 0x14,
    SHAPE_INVISIBLE = -1,
    FLOAT_ONE = 0x3F800000,
    POWER_TABLES = 12,
    POWER_ENTRIES = 128,
    POWER_WAYS = 4,
    POWER_SETS = POWER_ENTRIES / POWER_WAYS,
};

constinit static NuMC3DS_Hook ao_hook{};

/* shadePower depends only on its float inputs, keep exact results per worker across mesh destruction, exponent 1.0
   bypasses the table */
struct PowerEntry {
    unsigned value, exponent;
    float result;
};

struct TessellatorTables {
    std::atomic<void *> owner;
    PowerEntry powers[POWER_ENTRIES];
    unsigned char victim[POWER_SETS];
};

constinit static TessellatorTables tessellator_tables[POWER_TABLES]{};

/* a table is only read and written by the thread that claimed it, and that
   thread sees its own claim, so the lookup needs no barrier, Claiming a free
   slot is the only synchronized step */
static TessellatorTables *tables_for() {
    void *owner = runtime_thread_identity();
    for (unsigned i = 0; i < POWER_TABLES; i++) {
        void *current = std::atomic_load_explicit(&tessellator_tables[i].owner, std::memory_order_relaxed);
        if (!current &&
            std::atomic_compare_exchange_strong_explicit(&tessellator_tables[i].owner, &current, owner,
                                                         std::memory_order_acq_rel, std::memory_order_acquire)) {
            return &tessellator_tables[i];
        }
        if (current == owner) {
            return &tessellator_tables[i];
        }
    }
    return nullptr;
}

static float shade_power(TessellatorTables *table, float value, float exponent) {
    union {
        float f;
        unsigned u;
    } v = {value}, e = {exponent};
    unsigned set = (v.u * 0x9E3779B1u ^ e.u * 0x85EBCA77u) >> 27;
    PowerEntry *entries = table ? &table->powers[set * POWER_WAYS] : nullptr;
    for (unsigned way = 0; entries && way < POWER_WAYS; way++) {
        if (entries[way].value == v.u && entries[way].exponent == e.u) {
            return entries[way].result;
        }
    }
    float result = reinterpret_cast<float (*)(float, float)>(SEAM_BlockTessellator_shadePower)(value, exponent);
    mesh_cost_count(MESH_COUNT_AO_POWER);
    if (table) {
        PowerEntry *entry = &entries[table->victim[set]];
        table->victim[set] = (table->victim[set] + 1) & (POWER_WAYS - 1);
        entry->value = v.u;
        entry->exponent = e.u;
        entry->result = result;
    }
    return result;
}

static int cache_index(const unsigned char *cache, const Pos *p) {
    const int *origin = reinterpret_cast<const int *>(cache);
    return (p->z - origin[2]) + ((p->y - origin[1]) + (p->x - origin[0]) * CACHE_SIZE) * CACHE_SIZE;
}

/* the 20-cube cache includes the section's two-cell margin, AO samples remain
   inside that margin, so a cell index recovers the native lookup position */
static Pos cache_position(const unsigned char *cache, unsigned index) {
    const int *origin = reinterpret_cast<const int *>(cache);
    Pos p = {origin[0] + static_cast<int>(index / (CACHE_SIZE * CACHE_SIZE)),
             origin[1] + static_cast<int>(index / CACHE_SIZE % CACHE_SIZE),
             origin[2] + static_cast<int>(index % CACHE_SIZE)};
    return p;
}

static void *cache_block(unsigned char *cache, int index, int y) {
    if (static_cast<unsigned>(y) <
        static_cast<unsigned>(*reinterpret_cast<const short *>(
            *reinterpret_cast<const unsigned char *const *>(cache + REGION_CACHE_SOURCE) + BLOCK_SOURCE_HEIGHT))) {
        void *block = reinterpret_cast<void **>(cache)[CACHE_BLOCKS + index];
        if (block != *reinterpret_cast<void *const *>(SEAM_BlockTessellatorCache_unresolvedBlock)) {
            return block;
        }
    }
    Pos p = cache_position(cache, static_cast<unsigned>(index));
    return (reinterpret_cast<void *(*)(void *, const Pos *)>(SEAM_BlockRegionCache_getBlock))(cache, &p);
}

static LightPair cache_light(unsigned char *cache, int index) {
    const unsigned char *cell = cache + CACHE_LIGHT + index * 2;
    unsigned char not_computed = *reinterpret_cast<const unsigned char *>(SEAM_Light_notComputed);
    LightPair light;
    if (cell[1] != not_computed && cell[0] != not_computed) {
        light.lo = cell[0];
        light.hi = cell[1];
        return light;
    }
    Pos p = cache_position(cache, static_cast<unsigned>(index));
    reinterpret_cast<void (*)(LightPair *, void *, const Pos *)>(SEAM_BlockTessellatorCache_getLightColor)(&light,
                                                                                                           cache, &p);
    return light;
}

static int is_opaque(const void *block) {
    return (reinterpret_cast<const signed char *>(
               SEAM_Block_solidById))[static_cast<const unsigned char *>(block)[BLOCK_ID]] != 0;
}

/* GetBlockAmbientOcclusionShade (0x0071EE1C) */
static float shade_with_opacity(const void *block, int opaque) {
    const unsigned char *bytes = static_cast<const unsigned char *>(block);
    return (opaque || (bytes[BLOCK_FLAGS] & BLOCK_SHADE_FLAG)) ? 0.2f : 1.0f;
}

static float shade(const void *block) {
    return shade_with_opacity(block, is_opaque(block));
}

/* AverageAmbientOcclusionCornerBytes (0x004861D4): a zero pair counts as the
   center pair */
static LightPair average(LightPair a, LightPair b, LightPair c, LightPair center) {
    if (!a.lo && !a.hi) {
        a = center;
    }
    if (!b.lo && !b.hi) {
        b = center;
    }
    if (!c.lo && !c.hi) {
        c = center;
    }
    LightPair result = {static_cast<unsigned char>(static_cast<unsigned>(a.lo + b.lo + (c.lo + center.lo)) >> 2),
                        static_cast<unsigned char>(static_cast<unsigned>(a.hi + b.hi + (c.hi + center.hi)) >> 2)};
    return result;
}

/* AmbientOcclusionCalculator_computeAOColor (0x0070D7D0) */
static AmbientFaceColor ao_color(const unsigned char *ctx, TessellatorTables *powers, int keep_alpha, float value,
                      float exponent) {
    float shaded;
    union {
        float f;
        unsigned u;
    } bits = {exponent};
    if (bits.u == FLOAT_ONE) {
        shaded = value;
    } else {
        shaded = shade_power(powers, value, exponent);
    }
    const float *tint = reinterpret_cast<const float *>(ctx + CTX_TINT_COLOR);
    AmbientFaceColor color;
    if (ctx[CTX_TINT_ONLY]) {
        color.c[0] = tint[0];
        color.c[1] = tint[1];
        color.c[2] = ctx[CTX_TINT] ? 1.0f : 0.0f;
        color.c[3] = shaded;
    } else if (ctx[CTX_TINT]) {
        color.c[0] = tint[0] * shaded;
        color.c[1] = tint[1] * shaded;
        color.c[2] = tint[2] * shaded;
        color.c[3] = tint[3] * shaded;
    } else {
        color.c[0] = shaded;
        color.c[1] = shaded;
        color.c[2] = shaded;
        color.c[3] = keep_alpha ? 1.0f : shaded;
    }
    return color;
}

/* edge neighbors A[0..3] and corner neighbors B[0..3] of each face, offsets
   from the sampled plane position, in the order the native switch stores them */
struct SampleOffset {
    short cell;
    signed char y;
};

#define SAMPLE_OFFSET(x, y, z) {(z) + ((y) + (x) * CACHE_SIZE) * CACHE_SIZE, y}

static const SampleOffset edges[6][4] = {
    {SAMPLE_OFFSET(0, 0, -1), SAMPLE_OFFSET(-1, 0, 0), SAMPLE_OFFSET(0, 0, 1), SAMPLE_OFFSET(1, 0, 0)},
    {SAMPLE_OFFSET(0, 0, -1), SAMPLE_OFFSET(1, 0, 0), SAMPLE_OFFSET(0, 0, 1), SAMPLE_OFFSET(-1, 0, 0)},
    {SAMPLE_OFFSET(0, 1, 0), SAMPLE_OFFSET(-1, 0, 0), SAMPLE_OFFSET(0, -1, 0), SAMPLE_OFFSET(1, 0, 0)},
    {SAMPLE_OFFSET(0, 1, 0), SAMPLE_OFFSET(1, 0, 0), SAMPLE_OFFSET(0, -1, 0), SAMPLE_OFFSET(-1, 0, 0)},
    {SAMPLE_OFFSET(0, 1, 0), SAMPLE_OFFSET(0, 0, 1), SAMPLE_OFFSET(0, -1, 0), SAMPLE_OFFSET(0, 0, -1)},
    {SAMPLE_OFFSET(0, 1, 0), SAMPLE_OFFSET(0, 0, -1), SAMPLE_OFFSET(0, -1, 0), SAMPLE_OFFSET(0, 0, 1)},
};
static const SampleOffset corners[6][4] = {
    {SAMPLE_OFFSET(-1, 0, -1), SAMPLE_OFFSET(-1, 0, 1), SAMPLE_OFFSET(1, 0, 1), SAMPLE_OFFSET(1, 0, -1)},
    {SAMPLE_OFFSET(1, 0, -1), SAMPLE_OFFSET(1, 0, 1), SAMPLE_OFFSET(-1, 0, 1), SAMPLE_OFFSET(-1, 0, -1)},
    {SAMPLE_OFFSET(-1, 1, 0), SAMPLE_OFFSET(-1, -1, 0), SAMPLE_OFFSET(1, -1, 0), SAMPLE_OFFSET(1, 1, 0)},
    {SAMPLE_OFFSET(1, 1, 0), SAMPLE_OFFSET(1, -1, 0), SAMPLE_OFFSET(-1, -1, 0), SAMPLE_OFFSET(-1, 1, 0)},
    {SAMPLE_OFFSET(0, 1, 1), SAMPLE_OFFSET(0, -1, 1), SAMPLE_OFFSET(0, -1, -1), SAMPLE_OFFSET(0, 1, -1)},
    {SAMPLE_OFFSET(0, 1, -1), SAMPLE_OFFSET(0, -1, -1), SAMPLE_OFFSET(0, -1, 1), SAMPLE_OFFSET(0, 1, 1)},
};

#undef SAMPLE_OFFSET

static void face_ao(unsigned char *ctx, unsigned face, int keep_alpha) {
    unsigned char *cache = *reinterpret_cast<unsigned char **>(ctx + CTX_CACHE);
    const Pos *position = *reinterpret_cast<const Pos *const *>(ctx + CTX_POSITION);
    const int *direction = reinterpret_cast<const int *>(SEAM_BlockPos_facingDirections) + face * 3;
    Pos neighbor = {position->x + direction[0], position->y + direction[1], position->z + direction[2]};
    int position_cell = cache_index(cache, position);
    int neighbor_cell = position_cell + direction[2] + (direction[1] + direction[0] * CACHE_SIZE) * CACHE_SIZE;

    LightPair center;
    if (ctx[CTX_FACE_PLANE] && is_opaque(cache_block(cache, position_cell, position->y))) {
        center = cache_light(cache, neighbor_cell);
    } else {
        center = cache_light(cache, position_cell);
    }
    float center_shade = shade(cache_block(cache, neighbor_cell, neighbor.y));

    int plane_y = ctx[CTX_FACE_PLANE] ? neighbor.y : position->y;
    int plane_cell = ctx[CTX_FACE_PLANE] ? neighbor_cell : position_cell;
    LightPair edge_light[4];
    float edge_shade[4];
    int edge_opaque[4];
    for (unsigned i = 0; i < 4; i++) {
        edge_light[i] = cache_light(cache, plane_cell + edges[face][i].cell);
        const void *block = cache_block(cache, plane_cell + edges[face][i].cell, plane_y + edges[face][i].y);
        edge_opaque[i] = is_opaque(block);
        edge_shade[i] = shade_with_opacity(block, edge_opaque[i]);
    }

    /* a corner sample is skipped when both edges beside it are opaque, the second edge's sample stands in for
       it, native tests the edges in this order, which decides the cells it resolves */
    LightPair corner_light[4];
    float corner_shade[4];
    for (unsigned i = 0; i < 4; i++) {
        unsigned next = (i + 1) & 3;
        if (edge_opaque[i] && edge_opaque[next]) {
            corner_shade[i] = edge_shade[next];
            corner_light[i] = edge_light[next];
        } else {
            corner_shade[i] =
                shade(cache_block(cache, plane_cell + corners[face][i].cell, plane_y + corners[face][i].y));
            corner_light[i] = cache_light(cache, plane_cell + corners[face][i].cell);
        }
    }

    float s0 = edge_shade[0];
    float s1 = edge_shade[1];
    float s2 = edge_shade[2];
    float s3 = edge_shade[3];
    float corner[4];
    corner[0] = ((s0 + s1) + (corner_shade[0] + center_shade)) * 0.25f;
    corner[1] = ((s1 + s2) + (corner_shade[1] + center_shade)) * 0.25f;
    corner[2] = ((s2 + s3) + (corner_shade[2] + center_shade)) * 0.25f;
    corner[3] = ((s3 + s0) + (corner_shade[3] + center_shade)) * 0.25f;

    unsigned char *light_out = *reinterpret_cast<unsigned char **>(ctx + CTX_LIGHT_OUT);
    for (unsigned i = 0; i < 4; i++) {
        LightPair light = average(edge_light[i], corner_light[i], edge_light[(i + 1) & 3], center);
        light_out[i * 2] = light.lo;
        light_out[i * 2 + 1] = light.hi;
    }

    float exponent = *reinterpret_cast<const float *>(*reinterpret_cast<const unsigned char *const *>(ctx + CTX_BLOCK) +
                                                      BLOCK_ABOVE_EXPONENT);
    const unsigned char *above_block =
        static_cast<const unsigned char *>(cache_block(cache, position_cell + CACHE_SIZE, position->y + 1));
    const unsigned char *graphics = static_cast<const unsigned char *>(
        reinterpret_cast<void *const *>(SEAM_BlockGraphics_byId)[above_block[BLOCK_ID]]);
    float above_exponent = *reinterpret_cast<const int *>(graphics + GRAPHICS_SHAPE) == SHAPE_INVISIBLE
                               ? exponent
                               : *reinterpret_cast<const float *>(above_block + BLOCK_ABOVE_EXPONENT);
    float brightness = reinterpret_cast<const float *>(ctx + CTX_FACE_BRIGHTNESS)[face];
    AmbientFaceColor *colors = *reinterpret_cast<AmbientFaceColor **>(ctx + CTX_COLOR_OUT);
    TessellatorTables *powers = tables_for();
    for (unsigned i = 0; i < 4; i++) {
        float value = brightness * corner[i];
        colors[i] = ao_color(ctx, powers, keep_alpha, value, exponent);
        colors[i + 4] =
            above_exponent != exponent ? ao_color(ctx, powers, keep_alpha, value, above_exponent) : colors[i];
    }
}

static void native_face_ao(void *ctx, unsigned face, int keep_alpha) {
    reinterpret_cast<void (*)(void *, unsigned, int)>(ao_hook.trampoline)(ctx, face, keep_alpha);
}

static void calculate(void *ctx, unsigned face, int keep_alpha) {
    if (face > 5) {
        native_face_ao(ctx, face, keep_alpha);
        return;
    }
    unsigned started = mesh_cost_sample();
    face_ao(static_cast<unsigned char *>(ctx), face, keep_alpha);
    mesh_cost_add(MESH_COST_AO_FACE, started);
}

int ao_face_fast_install_hook() {
    for (unsigned i = 0; i < POWER_TABLES; i++) {
        for (unsigned j = 0; j < POWER_ENTRIES; j++) {
            tessellator_tables[i].powers[j].exponent = FLOAT_ONE;
        }
    }
    return hook_install_pair(&ao_hook, SEAM_AmbientOcclusionCalculator_calculateFace, calculate, 0xE92D4FF7u,
                             0xE3C010FFu);
}
