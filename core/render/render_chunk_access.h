#ifndef NUMC3DS_RENDER_CHUNK_ACCESS_H
#define NUMC3DS_RENDER_CHUNK_ACCESS_H

#include "../rt.h"

struct RenderSectionPosition {
    int x, y, z;
};

/* RenderChunk. distance_squared is the builder's cached sort distance */
struct RenderChunkView {
    u8 reserved00[0x4];
    float distance_squared;
    int position[3];
    int center[3];
    u8 reserved20[0xB0];
    void *builder;
    u8 reserved_d4[0x4];
    u32 build_state;
    u8 immediate;
};

static_assert(offsetof(RenderChunkView, distance_squared) == 0x4, "RenderChunkView.distance_squared");
static_assert(offsetof(RenderChunkView, position) == 0x8, "RenderChunkView.position");
static_assert(offsetof(RenderChunkView, center) == 0x14, "RenderChunkView.center");
static_assert(offsetof(RenderChunkView, builder) == 0xD0, "RenderChunkView.builder");
static_assert(offsetof(RenderChunkView, build_state) == 0xD8, "RenderChunkView.build_state");
static_assert(offsetof(RenderChunkView, immediate) == 0xDC, "RenderChunkView.immediate");

/* returned chunks are borrowed from the camera's current grid */
void *render_chunk_at(void *builder, const RenderSectionPosition *position);
int render_chunk_is_immediate(const void *chunk);
int render_chunk_is_building(const void *chunk);
int render_chunk_is_near(const void *chunk, const float *camera);
float render_chunk_distance_squared(const void *chunk, const float *camera);
RenderSectionPosition render_chunk_section_position(void *builder, const void *chunk);
RenderSectionPosition render_chunk_section_at_block(void *builder, const int *position);
int render_chunk_section_height(void *builder);

#endif
