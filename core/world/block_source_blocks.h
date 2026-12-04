#ifndef NUMC3DS_BLOCK_SOURCE_BLOCKS_H
#define NUMC3DS_BLOCK_SOURCE_BLOCKS_H

void block_source_get_block_id(unsigned char *result, const void *source, const int position[3]);
void block_source_get_block_data(unsigned char result[2], const void *source, const int position[3]);
unsigned char block_source_get_metadata(const void *source, const int position[3]);
int block_source_find_spawn_ground(const void *source, int position[3]);
int block_source_blocks_install_hooks();

#endif
