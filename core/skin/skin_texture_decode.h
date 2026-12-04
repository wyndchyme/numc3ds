#ifndef NUMC3DS_SKIN_TEXTURE_DECODE_H
#define NUMC3DS_SKIN_TEXTURE_DECODE_H

#include "skin_types.h"

/* the caller frees the returned linear RGBA buffer */
int skin_texture_decode(const numc3ds_u8 *source, u32 source_length, numc3ds_u8 **pixels_out,
                        u32 *length_out);

#endif
