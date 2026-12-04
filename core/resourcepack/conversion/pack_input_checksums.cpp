#include "pack_input_checksums.h"
#include "../download/pack_crc32.h"
void pack_input_checksums_begin(PackInputChecksums *state, u32 flags) {
    state->flags = flags;
    state->crc = ~0u;
    if (flags & PACK_INPUT_SHA256) {
        sha256_init(&state->sha);
    }
}
void pack_input_checksums_update(PackInputChecksums *state, const void *bytes, u32 count) {
    if (state->flags & PACK_INPUT_SHA256) {
        sha256_update(&state->sha, bytes, count);
    }
    if (state->flags & PACK_INPUT_CRC32) {
        state->crc = pack_crc32_update(state->crc, static_cast<const u8 *>(bytes), count);
    }
}
void pack_input_checksums_finish(PackInputChecksums *state) {
    if (state->flags & PACK_INPUT_SHA256) {
        sha256_final(&state->sha, state->digest);
    }
    state->crc = ~state->crc;
}
