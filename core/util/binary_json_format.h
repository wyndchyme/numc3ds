#ifndef NUMC3DS_BINARY_JSON_FORMAT_H
#define NUMC3DS_BINARY_JSON_FORMAT_H

#include "../rt.h"

enum BinaryJsonType {
    BINARY_JSON_NULL = 0,
    BINARY_JSON_BOOLEAN = 1,
    BINARY_JSON_INTEGER = 2,
    BINARY_JSON_FLOAT = 3,
    BINARY_JSON_ARRAY = 4,
    BINARY_JSON_STRING = 5,
    BINARY_JSON_OBJECT = 6,
    BINARY_JSON_TYPE_COUNT
};

enum BinaryJsonSection {
    BINARY_JSON_VALUES = 0,
    BINARY_JSON_STRINGS,
    BINARY_JSON_ARRAY_INDICES,
    BINARY_JSON_MEMBERS,
    BINARY_JSON_MEMBER_NAMES,
    BINARY_JSON_SECTION_COUNT
};

struct BinaryJsonValue {
    u32 type;
    u32 value;
    u32 offset;
};

struct BinaryJsonMember {
    u32 hash;
    u32 name;
    u32 value;
};

static_assert(sizeof(u32) == 4, "Binary JSON word width");
static_assert(sizeof(BinaryJsonValue) == 12, "Binary JSON value stride");
static_assert(offsetof(BinaryJsonValue, value) == 4, "Binary JSON value field");
static_assert(offsetof(BinaryJsonValue, offset) == 8, "Binary JSON offset field");
static_assert(sizeof(BinaryJsonMember) == 12, "Binary JSON member stride");
static_assert(offsetof(BinaryJsonMember, name) == 4, "Binary JSON member name field");
static_assert(offsetof(BinaryJsonMember, value) == 8, "Binary JSON member value field");

#endif
