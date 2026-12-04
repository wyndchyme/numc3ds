#ifndef NUMC3DS_PACK_DECRYPT_H
#define NUMC3DS_PACK_DECRYPT_H

#include "../../rt.h"

struct PackDecrypt;

PackDecrypt *pack_decrypt_begin(const char *source, const u8 *key, u32 key_length);
int pack_decrypt_step(PackDecrypt *decrypt);
const char *pack_decrypt_path(const PackDecrypt *decrypt);
int pack_decrypt_replace_source(PackDecrypt *decrypt);
void pack_decrypt_close(PackDecrypt *decrypt);

#endif
