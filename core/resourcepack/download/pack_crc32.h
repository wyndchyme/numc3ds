#ifndef NUMC3DS_PACK_CRC32_H
#define NUMC3DS_PACK_CRC32_H
#include "../../rt.h"
u32 pack_crc32_update(u32 crc, const u8 *bytes, u32 size);
#endif
