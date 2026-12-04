#include "item/item_instance_view.h"
#include "../item_validation_service.h"
#include "../item_aux_validation.h"
#include "../../internal.h"

CommandItemValidation command_item_validate_instance(const void *item_instance) {
    if (!item_instance || *static_cast<const unsigned char *>(item_instance) == 0) {
        return COMMAND_ITEM_NOT_FOUND;
    }

    /* in 3DS ItemInstance: +0x04 is valid (u8), +0x0c is item* */
    if (!*static_cast<const unsigned char *>(static_cast<const unsigned char *>(item_instance) + 4)) {
        return COMMAND_ITEM_NOT_FOUND;
    }

    void *item;
    item = static_cast<const ItemInstanceView *>(item_instance)->item;
    void *block = static_cast<const ItemInstanceView *>(item_instance)->block;
    if (!item && !block) {
        return COMMAND_ITEM_NOT_FOUND;
    }

    int auxiliary_value = static_cast<int>(
        *reinterpret_cast<const unsigned short *>(static_cast<const unsigned char *>(item_instance) + 2));
    if (auxiliary_value < 0 || auxiliary_value > 32767) {
        return COMMAND_ITEM_INVALID;
    }

    return command_item_aux_valid(item_instance) ? COMMAND_ITEM_VALID : COMMAND_ITEM_INVALID;
}
