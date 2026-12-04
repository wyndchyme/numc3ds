#ifndef NUMC3DS_ITEM_COMPONENTS_H
#define NUMC3DS_ITEM_COMPONENTS_H

struct NativeJsonValue;
struct NativeGstdString;

int command_item_components_apply(void *item_instance, const NativeJsonValue *components, NativeGstdString *error);

#endif
