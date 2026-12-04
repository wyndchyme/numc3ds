#ifndef NUMC3DS_LEVEL_CHUNK_BLOCKS_H
#define NUMC3DS_LEVEL_CHUNK_BLOCKS_H

struct ChunkBlockPos {
    unsigned char x;
    unsigned char z;
    short y;
};

void level_chunk_get_block_data(unsigned char result[2], const void *chunk, const ChunkBlockPos *position);
void level_chunk_get_block_id(unsigned char *result, const void *chunk, const ChunkBlockPos *position);
void level_chunk_get_brightness(unsigned char result[2], const void *chunk, const ChunkBlockPos *position);
void level_chunk_get_raw_brightness(unsigned char *result, const void *chunk, const ChunkBlockPos *position,
                                    const unsigned char *sky_darken);
void level_chunk_set_skylight(void *chunk, const ChunkBlockPos *position, const unsigned char *brightness);
int level_chunk_blocks_install_hooks();

#endif
