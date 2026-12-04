#ifndef NUMC3DS_JWT_H
#define NUMC3DS_JWT_H

#include "identity.h"

int jwt_es384(const Identity *identity, const char *payload, u32 payload_length, char *output, u32 capacity,
              u32 *output_length);

#endif
