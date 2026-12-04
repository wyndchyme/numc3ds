#ifndef NUMC3DS_PACK_JSON_H
#define NUMC3DS_PACK_JSON_H

#include "pack_export_stream.h"

#include "../../commands/native_types.h"

int pack_json_read(const char *path, NativeJsonValue *value);
int pack_json_parse(const u8 *bytes, u32 length, NativeJsonValue *value);
int pack_json_write(const char *path, NativeJsonValue *value);
int pack_json_export(NativeJsonValue *value, const PackExportStream *stream, u32 *size);
void pack_json_release(NativeJsonValue *value);
void *pack_json_member(void *object, const char *name);
void *pack_json_index(void *array, u32 index);
u32 pack_json_size(void *value);
const char *pack_json_string(void *value);
int pack_json_set_string(void *object, const char *name, const char *text);
int pack_json_set_uint(void *object, const char *name, u32 number);
int pack_json_copy_member(void *object, const char *name, void *value);
using PackJsonVisitFn = int (*)(void *context, const char *name, void *value);
int pack_json_visit(void *object, PackJsonVisitFn visit, void *context);
/* Bedrock atlas patching keeps higher-priority scalar values and array entries */
int pack_json_merge_defaults(void *destination, void *defaults);

#endif
