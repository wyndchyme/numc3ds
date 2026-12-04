#ifndef NUMC3DS_NATIVE_COMMAND_CONTEXT_H
#define NUMC3DS_NATIVE_COMMAND_CONTEXT_H

#include "native_schema.h"

struct NativeCommandContext {
    void *origin;
    void *input_bag;
    void *output_bag;
    void *player;
    void *level;
    void *game;
    const NativeSchemaOverload *schema;
};

const NativeCommandContext *native_command_context_current();
const NativeCommandContext *native_command_context_push(const NativeCommandContext *context);
void native_command_context_restore(const NativeCommandContext *previous);
int native_command_context_blockpos(const char *name, int position[3]);
int native_command_context_blockpos_at(const char *name, const int base[3], int position[3]);
int native_command_context_origin_blockpos(int position[3]);
void *native_command_context_block_source();
void native_command_context_output_string(const char *name, const char *value);
void native_command_context_output_int(const char *name, int value);
void native_command_context_output_float(const char *name, float value);
void native_command_context_output_bool(const char *name, int value);
void native_command_context_output_blockpos(const char *name, const int value[3]);
void native_command_context_output_entities(const char *name, void *const *entities, unsigned count);
void native_command_context_output_entity_name(const char *name, void *entity);
void native_command_context_output_strings(const char *name, const char *const *values, unsigned count);

#endif
