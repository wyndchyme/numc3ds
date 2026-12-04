#ifndef NUMC3DS_LEVEL_CHUNK_BULK_H
#define NUMC3DS_LEVEL_CHUNK_BULK_H

void level_chunk_set_all_block_ids(void *chunk, const unsigned char *begin, const unsigned char *end, int height);
void level_chunk_set_all_block_data(void *chunk, const unsigned char *begin, const unsigned char *end, int height);
int level_chunk_bulk_install_hooks();

#endif
