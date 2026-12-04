#ifndef NUMC3DS_PACK_NATIVE_DIGEST_H
#define NUMC3DS_PACK_NATIVE_DIGEST_H
#include "pack_input_reader.h"
#include "pack_file_digests.h"

/* inputs remain immutable until all temporary readers have been joined */
int pack_native_input_digest(const NativeInput *inputs, u32 prefix_length, u32 revision, u8 digest[32]);
int pack_native_input_fingerprint(const NativeInput *inputs, u32 prefix_length, u32 revision, u8 digest[32],
                                  u8 quick[16], u8 sources[16]);
int pack_native_input_fingerprint_files(const NativeInput *inputs, u32 prefix_length, u32 revision, u8 digest[32],
                                        u8 quick[16], u8 sources[16], PackFileDigests *files);
#endif
