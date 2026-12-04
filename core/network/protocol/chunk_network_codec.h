#ifndef NUMC3DS_CHUNK_NETWORK_CODEC_H
#define NUMC3DS_CHUNK_NETWORK_CODEC_H

int chunk_network_write_subchunks(void *chunk, void *output);
int chunk_network_read_subchunk(void *chunk, u32 index, void *input);

#endif
