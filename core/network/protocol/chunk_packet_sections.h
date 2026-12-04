#ifndef NUMC3DS_CHUNK_PACKET_SECTIONS_H
#define NUMC3DS_CHUNK_PACKET_SECTIONS_H

#include "../../rt.h"

enum { NETWORK_SECTION_BYTES = 1 + 4096 + 2048 + 2048 + 2048 };

/* the caller validates the complete packet before inspecting its sections */
u32 chunk_packet_retained_sections(const u8 *data, u8 sky_light, u8 block_light);

#endif
