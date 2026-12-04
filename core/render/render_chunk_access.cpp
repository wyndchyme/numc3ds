#include "render_chunk_access.h"
#include "../rt.h"

enum {
    BUILDER_CAMERA = 0x908,
    CAMERA_GRID_MIN = 0x240,
    CAMERA_GRID_SIZE = 0x258,
    CAMERA_GRID_LAYER_SIZE = 0x264,
    CAMERA_SECTION_HEIGHT = 0x26c,
    CAMERA_GRID = 0x270,
    BUILDING = 1
};

void *render_chunk_at(void *builder, const RenderSectionPosition *position) {
    const u8 *camera = *reinterpret_cast<const u8 **>(static_cast<u8 *>(builder) + BUILDER_CAMERA);
    const int *minimum = reinterpret_cast<const int *>(camera + CAMERA_GRID_MIN);
    const int *size = reinterpret_cast<const int *>(camera + CAMERA_GRID_SIZE);
    int x = position->x - minimum[0];
    int y = position->y - minimum[1];
    int z = position->z - minimum[2];
    if (static_cast<unsigned>(x) >= static_cast<unsigned>(size[0]) ||
        static_cast<unsigned>(y) >= static_cast<unsigned>(size[1]) ||
        static_cast<unsigned>(z) >= static_cast<unsigned>(size[2])) {
        return nullptr;
    }
    void *const *grid = *reinterpret_cast<void *const *const *>(camera + CAMERA_GRID);
    unsigned index = y * *reinterpret_cast<const unsigned *>(camera + CAMERA_GRID_LAYER_SIZE) + z * size[0] + x;
    return grid[index];
}

int render_chunk_is_immediate(const void *chunk) {
    return (static_cast<const RenderChunkView *>(chunk))->immediate != 0;
}

int render_chunk_is_building(const void *chunk) {
    return (static_cast<const RenderChunkView *>(chunk))->build_state == BUILDING;
}

float render_chunk_distance_squared(const void *chunk, const float *camera) {
    const int *center = static_cast<const RenderChunkView *>(chunk)->center;
    float x = center[0] - camera[0];
    float y = center[1] - camera[1];
    float z = center[2] - camera[2];
    return x * x + y * y + z * z;
}

int render_chunk_is_near(const void *chunk, const float *camera) {
    return render_chunk_distance_squared(chunk, camera) < 576.0f;
}

RenderSectionPosition render_chunk_section_position(void *builder, const void *chunk) {
    return render_chunk_section_at_block(builder, static_cast<const RenderChunkView *>(chunk)->position);
}

int render_chunk_section_height(void *builder) {
    const u8 *camera = *reinterpret_cast<const u8 **>(static_cast<u8 *>(builder) + BUILDER_CAMERA);
    return *reinterpret_cast<const int *>(camera + CAMERA_SECTION_HEIGHT);
}

RenderSectionPosition render_chunk_section_at_block(void *builder, const int *position) {
    const u8 *camera = *reinterpret_cast<const u8 **>(static_cast<u8 *>(builder) + BUILDER_CAMERA);
    int height = *reinterpret_cast<const int *>(camera + CAMERA_SECTION_HEIGHT);
    return (RenderSectionPosition){position[0] >> 4, position[1] / height, position[2] >> 4};
}
