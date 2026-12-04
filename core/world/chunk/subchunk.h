#ifndef NUMC3DS_WORLD_CHUNK_SUBCHUNK_H
#define NUMC3DS_WORLD_CHUNK_SUBCHUNK_H

struct SubChunk;

SubChunk *subchunk_create(int initialize_skylight, int full_brightness);
void subchunk_destroy(SubChunk *subchunk);

#endif
