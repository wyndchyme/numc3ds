#ifndef NUMC3DS_NATIVE_COMMAND_TYPES_H
#define NUMC3DS_NATIVE_COMMAND_TYPES_H

#include "../rt.h"
#include "../native_string.h"

struct NativeJsonValue {
    u8 storage[0x14];
};

struct NativeSharedCommand {
    u32 object;
    u32 control;
};

struct NativeVector {
    u32 begin;
    u32 end;
    u32 capacity;
};

struct NativeCommandExtraction {
    NativeVector values;
    u32 type;
    NativeGstdString name;
};

struct NativeCommandTarget {
    void *origin;
    u8 selector_mode;
    u8 reserved_05[3];
    NativeVector resolvers;
    NativeVector matches;
    u8 resolved;
    u8 reserved_21[3];
};

struct NativeCommandCallback {
    u32 storage[2];
    u32 manager;
    u32 invoker;
};

struct NativeCommandParameter {
    u32 type;
    NativeGstdString name;
    u8 optional;
    u8 target_main;
    u8 target_players_only;
    u8 target_allow_dead_players;
    NativeGstdString enum_name;
};

struct NativeCommandOverload {
    NativeGstdString name;
    NativeGstdString token;
    NativeGstdString cached_token;
    NativeVector input;
    NativeVector output;
    NativeVector callbacks;
    u32 formatter;
    u8 required_parameter_count;
    u8 reserved_35[3];
    NativeGstdString step_name;
    u8 output_to_speech;
    u8 reserved_3d[3];
};

struct NativeCommand {
    NativeGstdString name;
    u8 reserved_04;
    u8 permission;
    u8 reserved_06[2];
    u8 player_origin_policy;
    u8 reserved_09[3];
    NativeGstdString description;
    NativeGstdString usage;
    u8 flags_14;
    u8 requires_edu;
    u8 requires_chat_permission;
    u8 requires_tell_permission;
    u8 is_hidden;
    u8 allows_indirect_exec;
    u8 reserved_1a[2];
    NativeVector overloads;
};

struct NativeIntellisenseCommandOverload {
    u32 version;
    NativeGstdString command_name;
    NativeGstdString overload_name;
    NativeGstdString token;
    NativeVector input;
    NativeGstdString usage;
    NativeVector extractions_or_output;
    u32 reserved_2c;
};

struct NativeCommandMapNode {
    u8 color;
    u8 reserved_01[3];
    NativeCommandMapNode *parent;
    NativeCommandMapNode *left;
    NativeCommandMapNode *right;
    NativeGstdString key;
    NativeVector commands;
};

struct NativeCommandNameMapNode {
    u8 color;
    u8 reserved_01[3];
    NativeCommandNameMapNode *parent;
    NativeCommandNameMapNode *left;
    NativeCommandNameMapNode *right;
    NativeGstdString key;
    NativeGstdString value;
};

struct NativeCommandMap {
    void *blocks;
    NativeCommandMapNode *free_list;
    u8 *next;
    u8 *end;
    NativeCommandMapNode *header;
    u32 count;
    u8 reserved_18;
    u8 reserved_19;
    u8 reserved_1a[2];
};

static_assert(sizeof(NativeGstdString) == 0x04, "NativeGstdString ABI");
static_assert(sizeof(NativeJsonValue) == 0x14, "NativeJsonValue ABI");
static_assert(sizeof(NativeCommandExtraction) == 0x14, "NativeCommandExtraction ABI");
static_assert(sizeof(NativeCommandTarget) == 0x24, "NativeCommandTarget ABI");
static_assert(sizeof(NativeSharedCommand) == 0x08, "NativeSharedCommand ABI");
static_assert(sizeof(NativeCommandCallback) == 0x10, "NativeCommandCallback ABI");
static_assert(sizeof(NativeCommandParameter) == 0x10, "NativeCommandParameter ABI");
static_assert(sizeof(NativeCommandOverload) == 0x40, "NativeCommandOverload ABI");
static_assert(sizeof(NativeCommand) == 0x28, "NativeCommand ABI");
static_assert(sizeof(NativeIntellisenseCommandOverload) == 0x30, "NativeIntellisenseCommandOverload ABI");
static_assert(sizeof(NativeCommandMapNode) == 0x20, "NativeCommandMapNode ABI");
static_assert(sizeof(NativeCommandNameMapNode) == 0x18, "NativeCommandNameMapNode ABI");
static_assert(sizeof(NativeCommandMap) == 0x1c, "NativeCommandMap ABI");

#endif
