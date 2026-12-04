#include "initial_lighting_scan.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../opt/lighting/subchunk_light_read.h"

enum {
    CONTEXT_BYTES = 0x1A4,
    CENTER_SECTION = 21,
    TOUCHED_SECTIONS = 0xF0,
    DEFAULT_LIGHT = 0x15D,
    DEFAULT_BLOCK = 0x15E,
    CHUNK_POSITION = 0x20,
    CENTER_PACKED_POSITION = 0x10410,
    BLOCK_PROPAGATION = 0x20000000,
    SKY_PROPAGATION = 0x40000000
};

constinit static NuMC3DS_Hook scan_hook{};

using InitializeFn = void (*)(void *, void *, unsigned, const int *, int, int);
using ContextFn = void (*)(void *);
using PropagateFn = void (*)(void *, unsigned);
using CreateFn = void (*)(void *, unsigned, unsigned, unsigned);
using SetLightFn = void (*)(SubChunk *, unsigned, unsigned char);

static int sky_neighbors_satisfied(const SubChunk *section, unsigned cell, unsigned x, unsigned y, unsigned z,
                                   unsigned sky) {
    if (x - 1u >= 14u || y - 1u >= 14u || z - 1u >= 14u) {
        return 0;
    }
    unsigned minimum = sky ? sky - 1 : 0;
    const unsigned char *light = reinterpret_cast<const SubChunkView *>(section)->light;
    if (!light) {
        return (*reinterpret_cast<const unsigned char *>(SEAM_SubChunk_defaultLightingByte) >> 4) >= minimum;
    }
    return (light[cell - 256] >> 4) >= minimum && (light[cell + 256] >> 4) >= minimum &&
           (light[cell - 16] >> 4) >= minimum && (light[cell + 16] >> 4) >= minimum &&
           (light[cell - 1] >> 4) >= minimum && (light[cell + 1] >> 4) >= minimum;
}

/* the native constructor fixes the packed-position masks and section grid
   the initial scan visits only its center section in z, x, y order */
static void scan(void *chunk, void *source, unsigned section_index) {
    unsigned context_words[CONTEXT_BYTES / sizeof(unsigned)];
    unsigned char *context = reinterpret_cast<unsigned char *>(context_words);
    reinterpret_cast<InitializeFn>(SEAM_SubChunkRelighter_initializeNeighborhood)(
        context, source, section_index,
        reinterpret_cast<const int *>(static_cast<const unsigned char *>(chunk) + CHUNK_POSITION), 0, 0);
    SubChunk **sections = reinterpret_cast<SubChunk **>(context);
    const unsigned char *emission = reinterpret_cast<const unsigned char *>(SEAM_Block_mLightEmission);
    for (unsigned z = 0; z < 16; z++) {
        for (unsigned x = 0; x < 16; x++) {
            unsigned column = x * 256 + z * 16;
            unsigned packed_column = CENTER_PACKED_POSITION | (x << 12) | (z << 6);
            for (unsigned y = 0; y < 16; y++) {
                unsigned cell = column + y;
                SubChunk *section = sections[CENTER_SECTION];
                unsigned block =
                    section ? reinterpret_cast<const unsigned char *>(section)[cell] : context[DEFAULT_BLOCK];
                unsigned light = section ? subchunk_light_read(section, cell) : context[DEFAULT_LIGHT];
                unsigned sky = light >> 4;
                unsigned emitted = emission[block] & 15u;
                unsigned minimum = *reinterpret_cast<const unsigned char *>(SEAM_Light_minLight);
                if (sky == minimum && emitted == minimum) {
                    continue;
                }
                if (!section) {
                    reinterpret_cast<CreateFn>(SEAM_SubChunkRelighter_createSubChunk)(context, 1, 1, 1);
                    section = sections[CENTER_SECTION];
                }
                context[TOUCHED_SECTIONS + CENTER_SECTION] = 1;
                light = subchunk_light_read(section, cell);
                unsigned existing_sky = light >> 4;
                unsigned existing_block = light & 15u;
                unsigned result_sky = sky > existing_sky ? sky : existing_sky;
                unsigned result_block = emitted > existing_block ? emitted : existing_block;
                reinterpret_cast<SetLightFn>(SEAM_SubChunk_setLightingByte)(
                    section, cell, static_cast<unsigned char>((result_sky << 4) | result_block));
                /* sky propagation loses at least one level, these interior
                   neighbors already meet its maximum possible result */
                if (!emitted && sky_neighbors_satisfied(section, cell, x, y, z, result_sky)) {
                    continue;
                }
                unsigned packed = packed_column | y;
                if (emitted) {
                    packed |= BLOCK_PROPAGATION;
                }
                if (sky) {
                    packed |= SKY_PROPAGATION;
                }
                reinterpret_cast<PropagateFn>(SEAM_SubChunkRelighter_propagateToSixNeighbors)(context, packed);
            }
        }
    }
    reinterpret_cast<ContextFn>(SEAM_SubChunkRelighter_drainPropagationQueue)(context);
    reinterpret_cast<ContextFn>(SEAM_SubChunkRelighter_destroy)(context);
}

int initial_lighting_scan_install() {
    return hook_install_pair(&scan_hook, SEAM_LevelChunk_generateOriginalLightingForSubChunk, scan, 0xE92D4FF0u,
                             0xE24DDF79u);
}
