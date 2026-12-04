#ifndef NUMC3DS_NATIVE_COMMAND_REGISTRATION_H
#define NUMC3DS_NATIVE_COMMAND_REGISTRATION_H

#include "native_callbacks.h"

int native_command_registration_register(void *parser);
NativeCommandInvokerFn native_command_client_callback(const NativeSchemaOverload &schema, unsigned step, unsigned version);

#endif
