#ifndef NUMC3DS_PACK_BINARY_JSON_H
#define NUMC3DS_PACK_BINARY_JSON_H

#include "pack_json.h"

int pack_binary_json_write(const char *path, void *root);
int pack_binary_json_convert(const char *source);
int pack_binary_json_read(const char *path, NativeJsonValue *value);

#endif
