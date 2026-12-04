#include "ime_internal.h"
#include <cstddef>

enum { WNN_MAGIC = 0x314E4E57, WNN_VERSION = 1, WNN_DICTIONARIES = 7, WNN_CONNECTIONS = 1, WNN_SLOTS = 20 };
struct WnnHeader {
    unsigned magic, version, dictionaries, connections, bytes, entries_offset, entries, reserved;
};
struct WnnEntry {
    unsigned offset, bytes;
};
static_assert(sizeof(WnnHeader) == 32, "Japanese dictionary header");
static_assert(sizeof(WnnEntry) == 8, "Japanese dictionary table entry");

NJ_UINT8 *dic_data[WNN_SLOTS];
NJ_UINT8 *con_data[WNN_CONNECTIONS];

static unsigned word(const unsigned char *bytes) {
    return bytes[0] | static_cast<unsigned>(bytes[1]) << 8 | static_cast<unsigned>(bytes[2]) << 16 |
           static_cast<unsigned>(bytes[3]) << 24;
}

int ime_japanese_dictionary(void *memory, const void *data, unsigned bytes) {
    ImeSession *session = static_cast<ImeSession *>(memory);
    if (!session || session->magic != 0x494d4531) {
        return IME_INVALID_ARGUMENT;
    }
    if (!data) {
        ime_zero(dic_data, sizeof(dic_data));
        ime_zero(con_data, sizeof(con_data));
        return njx_init(&session->engine);
    }
    if ((reinterpret_cast<__UINTPTR_TYPE__>(data) & 3) ||
        bytes < sizeof(WnnHeader) + (WNN_DICTIONARIES + WNN_CONNECTIONS) * sizeof(WnnEntry)) {
        return IME_INVALID_ARGUMENT;
    }
    const unsigned char *header = static_cast<const unsigned char *>(data);
    if (word(header + offsetof(WnnHeader, magic)) != WNN_MAGIC ||
        word(header + offsetof(WnnHeader, version)) != WNN_VERSION ||
        word(header + offsetof(WnnHeader, dictionaries)) != WNN_DICTIONARIES ||
        word(header + offsetof(WnnHeader, connections)) != WNN_CONNECTIONS ||
        word(header + offsetof(WnnHeader, bytes)) != bytes ||
        word(header + offsetof(WnnHeader, entries_offset)) != sizeof(WnnHeader) ||
        word(header + offsetof(WnnHeader, entries)) != WNN_DICTIONARIES + WNN_CONNECTIONS ||
        word(header + offsetof(WnnHeader, reserved))) {
        return IME_INVALID_ARGUMENT;
    }
    NJ_UINT8 *tables[WNN_DICTIONARIES + WNN_CONNECTIONS];
    unsigned end = sizeof(WnnHeader) + sizeof(tables) / sizeof(tables[0]) * sizeof(WnnEntry);
    for (unsigned index = 0; index < WNN_DICTIONARIES + WNN_CONNECTIONS; index++) {
        const unsigned char *entry = header + sizeof(WnnHeader) + index * sizeof(WnnEntry);
        unsigned offset = word(entry + offsetof(WnnEntry, offset));
        unsigned length = word(entry + offsetof(WnnEntry, bytes));
        if ((offset & 3) || offset < end || offset > bytes || length < 16 || length > bytes - offset) {
            return IME_INVALID_ARGUMENT;
        }
        tables[index] = const_cast<NJ_UINT8 *>(header) + offset;
        end = offset + length;
    }
    if (end != bytes || njx_init(&session->engine) < 0) {
        return IME_INVALID_ARGUMENT;
    }
    for (unsigned index = 0; index < WNN_DICTIONARIES; index++) {
        dic_data[index] = tables[index];
    }
    con_data[0] = tables[WNN_DICTIONARIES];
    return 0;
}
