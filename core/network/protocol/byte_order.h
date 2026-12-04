#ifndef NUMC3DS_BYTE_ORDER_H
#define NUMC3DS_BYTE_ORDER_H

#include <3ds/types.h>

/* wire fields are byte arrays, so these helpers never depend on the alignment of the buffer */
static inline u16 load_be16(const u8 *bytes) {
    return static_cast<u16>(bytes[0] << 8 | bytes[1]);
}

static inline u32 load_be32(const u8 *bytes) {
    return static_cast<u32>(bytes[0]) << 24 | static_cast<u32>(bytes[1]) << 16 | static_cast<u32>(bytes[2]) << 8 |
           bytes[3];
}

static inline u64 load_be64(const u8 *bytes) {
    return static_cast<u64>(load_be32(bytes)) << 32 | load_be32(bytes + 4);
}

static inline u32 load_le32(const u8 *bytes) {
    return bytes[0] | static_cast<u32>(bytes[1]) << 8 | static_cast<u32>(bytes[2]) << 16 |
           static_cast<u32>(bytes[3]) << 24;
}

static inline u64 load_le64(const u8 *bytes) {
    return static_cast<u64>(load_le32(bytes + 4)) << 32 | load_le32(bytes);
}

static inline void store_be16(u8 *bytes, u16 value) {
    bytes[0] = static_cast<u8>(value >> 8);
    bytes[1] = static_cast<u8>(value);
}

static inline void store_be32(u8 *bytes, u32 value) {
    bytes[0] = static_cast<u8>(value >> 24);
    bytes[1] = static_cast<u8>(value >> 16);
    bytes[2] = static_cast<u8>(value >> 8);
    bytes[3] = static_cast<u8>(value);
}

static inline void store_be64(u8 *bytes, u64 value) {
    store_be32(bytes, static_cast<u32>(value >> 32));
    store_be32(bytes + 4, static_cast<u32>(value));
}

static inline void store_le32(u8 *bytes, u32 value) {
    bytes[0] = static_cast<u8>(value);
    bytes[1] = static_cast<u8>(value >> 8);
    bytes[2] = static_cast<u8>(value >> 16);
    bytes[3] = static_cast<u8>(value >> 24);
}

#endif
