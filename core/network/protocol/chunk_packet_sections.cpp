#include "chunk_packet_sections.h"

struct NetworkSection {
    u8 version;
    u8 blocks[4096];
    u8 metadata[2048];
    u8 sky_light[2048];
    u8 block_light[2048];
};

static_assert(sizeof(NetworkSection) == NETWORK_SECTION_BYTES, "MCPE legacy section layout");

static int uniform(const u8 *bytes, u32 count, u8 value) {
    for (u32 i = 0; i < count; i++) {
        if (bytes[i] != value) {
            return 0;
        }
    }
    return 1;
}

u32 chunk_packet_retained_sections(const u8 *data, u8 sky_light, u8 block_light) {
    u32 count = data[0];
    if (sky_light > 15 || block_light > 15) {
        return count;
    }
    while (count) {
        const NetworkSection *section = static_cast<const NetworkSection *>(
            static_cast<const void *>(data + 1 + (count - 1) * sizeof(NetworkSection)));
        if (section->version || !uniform(section->blocks, sizeof(section->blocks), 0) ||
            !uniform(section->metadata, sizeof(section->metadata), 0) ||
            !uniform(section->sky_light, sizeof(section->sky_light), sky_light | (sky_light << 4)) ||
            !uniform(section->block_light, sizeof(section->block_light), block_light | (block_light << 4))) {
            break;
        }
        count--;
    }
    return count;
}
