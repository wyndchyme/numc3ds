#ifndef NUMC3DS_ZIP_FORMAT_H
#define NUMC3DS_ZIP_FORMAT_H

#include "../../rt.h"

enum {
    ZIP_LOCAL_SIGNATURE = 0x04034B50u,
    ZIP_CENTRAL_SIGNATURE = 0x02014B50u,
    ZIP_END_SIGNATURE = 0x06054B50u,
    ZIP_DESCRIPTOR_SIGNATURE = 0x08074B50u,
    ZIP_METHOD_STORED = 0,
    ZIP_METHOD_DEFLATE = 8,
    ZIP_FLAG_ENCRYPTED = 1,
    ZIP_FLAG_DESCRIPTOR = 8,
    ZIP_FLAG_STRONG_ENCRYPTION = 64,
    ZIP_FLAG_UTF8 = 2048,
    ZIP_VERSION_20 = 20,
    ZIP_DOS_DATE_1980_01_01 = 0x21,
    ZIP_COMMENT_LIMIT = 65535
};

struct [[gnu::packed]] ZipLocalHeader {
    u32 signature;
    u16 version;
    u16 flags;
    u16 method;
    u16 time;
    u16 date;
    u32 crc;
    u32 compressed_size;
    u32 size;
    u16 name_length;
    u16 extra_length;
};

struct [[gnu::packed]] ZipCentralHeader {
    u32 signature;
    u16 creator_version;
    u16 version;
    u16 flags;
    u16 method;
    u16 time;
    u16 date;
    u32 crc;
    u32 compressed_size;
    u32 size;
    u16 name_length;
    u16 extra_length;
    u16 comment_length;
    u16 disk;
    u16 internal_attributes;
    u32 external_attributes;
    u32 local_offset;
};

struct [[gnu::packed]] ZipEndHeader {
    u32 signature;
    u16 disk;
    u16 directory_disk;
    u16 disk_entries;
    u16 entries;
    u32 directory_size;
    u32 directory_offset;
    u16 comment_length;
};

struct ZipDataDescriptor {
    u32 signature;
    u32 crc;
    u32 compressed_size;
    u32 size;
};

static_assert(sizeof(ZipLocalHeader) == 30, "ZIP local header");
static_assert(sizeof(ZipCentralHeader) == 46, "ZIP central header");
static_assert(sizeof(ZipEndHeader) == 22, "ZIP end record");
static_assert(sizeof(ZipDataDescriptor) == 16, "ZIP data descriptor");
static_assert(offsetof(ZipLocalHeader, crc) == 14, "ZIP local CRC");
static_assert(offsetof(ZipCentralHeader, local_offset) == 42, "ZIP local offset");
static_assert(offsetof(ZipEndHeader, comment_length) == 20, "ZIP comment length");

#endif
