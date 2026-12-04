#ifndef NUMC3DS_REPLACE_ITEM_SERVICE_H
#define NUMC3DS_REPLACE_ITEM_SERVICE_H

enum ReplaceItemResult {
    REPLACE_ITEM_OK,
    REPLACE_ITEM_NO_CONTAINER,
    REPLACE_ITEM_BAD_SLOT,
    REPLACE_ITEM_FAILED,
    REPLACE_ITEM_BAD_COMPONENTS
};
struct NativeJsonValue;
struct NativeGstdString;

ReplaceItemResult replace_item_block(void *source, const int position[3], const char *slot_type, int slot_id,
                                     const char *item_name, int amount, int data, const NativeJsonValue *components,
                                     int *maximum_slot, NativeGstdString *component_error);
ReplaceItemResult replace_item_entity(void *entity, const char *slot_type, int slot_id, const char *item_name,
                                      int amount, int data, const NativeJsonValue *components, int *maximum_slot,
                                      NativeGstdString *component_error);

#endif
