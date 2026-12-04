#ifndef NUMC3DS_CHUNK_RECORD_FORMAT_H
#define NUMC3DS_CHUNK_RECORD_FORMAT_H

enum { CHUNK_RECORD_LEGACY_EXTRA_DATA = 3, CHUNK_RECORD_FULL_HEIGHT = 4 };

unsigned int chunk_record_decode_extra_data_key(unsigned int key,
                                                unsigned int record_version) asm("chunk_record_decode_extra_data_key");
void chunk_record_read_legacy_extra_data(void *chunk, void *input);

#endif
