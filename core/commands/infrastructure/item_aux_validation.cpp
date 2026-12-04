#include "../item_aux_validation.h"
#include "../../entity_type_enum.h"
#include "../../internal.h"
#include "item/item_instance_view.h"

using AuxValidFn = int (*)(void *, int);

static int block_aux_valid(void *block, int auxiliary) {
    unsigned vtable = *static_cast<const unsigned *>(block);
    if (vtable == SEAM_ConcreteBlock_vtable || vtable == SEAM_ConcretePowderBlock_vtable) {
        return static_cast<unsigned>(auxiliary) < 16;
    }
    if (vtable == SEAM_GlazedTerracottaBlock_vtable) {
        return auxiliary == 0;
    }
    if (vtable == SEAM_SpongeBlock_vtable) {
        return static_cast<unsigned>(auxiliary) < 2;
    }
    if (vtable == SEAM_StoneSlabBlock_vtable) {
        return static_cast<unsigned>(auxiliary) < 8;
    }
    if (vtable == SEAM_WoodSlabBlock_vtable) {
        return static_cast<unsigned>(auxiliary) < 6;
    }
    AuxValidFn native = reinterpret_cast<AuxValidFn *>(vtable)[0x5c / sizeof(void *)];
    return native ? native(block, auxiliary) : 1;
}

/* the 3DS vtables lost these MCPE predicates, use the native ones where the executable still has them */
int command_item_aux_valid(const void *instance) {
    const ItemInstanceView *view = static_cast<const ItemInstanceView *>(instance);
    void *item = view->item;
    void *block = view->block;
    int auxiliary = view->auxiliary;
    if (!item) {
        return block && block_aux_valid(block, auxiliary);
    }
    unsigned vtable = *static_cast<const unsigned *>(item);
    if (vtable == SEAM_SkullItem_vtable || vtable == SEAM_BoatItem_vtable) {
        return static_cast<unsigned>(auxiliary) < 6;
    }
    if (vtable == SEAM_BucketItem_vtable) {
        return auxiliary == 0 || auxiliary == 1 || auxiliary == 8 || auxiliary == 10;
    }
    if (vtable == SEAM_ArrowItem_vtable) {
        return auxiliary == 0 || (auxiliary > 5 && reinterpret_cast<AuxValidFn>(SEAM_PotionItem_isValidAuxValue)(
                                                       *reinterpret_cast<void **>(SEAM_Item_potion), auxiliary));
    }
    if (item == item_from_arg("bed")) {
        return static_cast<unsigned>(auxiliary) < 16;
    }
    if (item == item_from_arg("spawn_egg")) {
        int actual = entity_type_from_legacy_id(auxiliary);
        static const int excluded[] = {0x10b34, 0xb35, 0x314, 0x315, 0x13f, 0x138, 0x13e};
        for (unsigned index = 0; index < sizeof(excluded) / sizeof(excluded[0]); index++) {
            if (((excluded[index] ^ auxiliary) & 0xff) == 0) {
                return 0;
            }
        }
        return (actual & 0x100) != 0;
    }
    AuxValidFn native = reinterpret_cast<AuxValidFn *>(vtable)[0x90 / sizeof(void *)];
    if (native) {
        return native(item, auxiliary);
    }
    int id = reinterpret_cast<int (*)(const void *)>(SEAM_ItemInstance_getId)(instance);
    if (static_cast<unsigned>(id) < 256) {
        block = reinterpret_cast<void **>(SEAM_BlockRegistry_byNumericId)[id];
        return block && block_aux_valid(block, auxiliary);
    }
    return 1;
}
