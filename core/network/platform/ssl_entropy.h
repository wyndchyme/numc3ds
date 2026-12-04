#ifndef NUMC3DS_SSL_ENTROPY_H
#define NUMC3DS_SSL_ENTROPY_H

#include <3ds/types.h>

[[nodiscard]] int ssl_entropy_fill(u8 *output, u32 length);

#endif
