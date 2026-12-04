#ifndef NUMC3DS_ENTITY_MESSAGE_SERVICE_H
#define NUMC3DS_ENTITY_MESSAGE_SERVICE_H

#include "../native_string.h"

int command_entity_display_localizable(void *entity, const char *key, const char *const *arguments, unsigned count);
int command_entity_display_text(void *entity, const NativeGstdString &text, bool output_to_speech);

#endif
