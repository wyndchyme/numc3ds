#ifndef NUMC3DS_NATIVE_COMMAND_CALLBACKS_H
#define NUMC3DS_NATIVE_COMMAND_CALLBACKS_H

#include "native_schema.h"
#include "../native_string.h"

using NativeCommandHandlerFn = int (*)(void *, void *, void *, const char *);
using NativeCommandInvokerFn = u32 (*)(void *, void *, void *, void *);

void native_callback_init(NativeCommandCallback *callback, const NativeSchemaOverload *schema,
                          NativeCommandInvokerFn invoker, void *parser);
u32 native_callback_invoke_handler(void *storage, void *origin, void *input_bag, void *output_bag,
                                   NativeCommandHandlerFn handler);
void native_enum_callback_init(NativeCommandCallback *callback, const NativeSchemaParameter *schema, void *parser);
int native_enum_callback_available(const NativeSchemaParameter *schema);
bool native_command_execute_request(void *game, void **origin, NativeGstdString *command);

void *native_callback_current_output_bag();
u32 native_callback_current_result();
int native_callback_is_active();
void native_callback_set_error_result();
void native_callback_set_result(u32 result);

#endif
