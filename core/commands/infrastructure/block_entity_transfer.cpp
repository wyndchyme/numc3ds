#include "../block_entity_transfer.h"
#include "../../internal.h"

enum {
    BLOCK_ENTITY_VTBL_SAVE = 3,
    BLOCK_ENTITY_VTBL_LOAD = 2,
};

using BlockEntityFn = void *(*)(void *, const int *);
using BlockEntityLoadFn = void (*)(void *, void *);
using BlockEntitySaveFn = void (*)(void *, void *);
using BlockEntityChangedFn = void (*)(void *);

int block_entity_snapshot_save(void *source, const int position[3], void **tag_out) {
    if (!tag_out) {
        return -1;
    }
    *tag_out = nullptr;
    if (!source || !position) {
        return -1;
    }
    void *entity = reinterpret_cast<BlockEntityFn>(SEAM_BlockSource_getBlockEntity)(source, position);
    if (!entity) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(entity);
    if (!vtable || !vtable[BLOCK_ENTITY_VTBL_SAVE]) {
        return -1;
    }
    void *tag = s->host.heap_alloc(0x1c);
    if (!tag) {
        return -1;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_CompoundTag_ctor)(tag);
    reinterpret_cast<BlockEntitySaveFn>(vtable[BLOCK_ENTITY_VTBL_SAVE])(entity, tag);
    *tag_out = tag;
    return 1;
}

int block_entity_snapshot_load(void *source, const int position[3], void *tag) {
    if (!source || !position || !tag) {
        return 0;
    }
    void *entity = reinterpret_cast<BlockEntityFn>(SEAM_BlockSource_getBlockEntity)(source, position);
    if (!entity) {
        return 0;
    }
    void **vtable = *static_cast<void ***>(entity);
    if (!vtable || !vtable[BLOCK_ENTITY_VTBL_LOAD]) {
        return 0;
    }
    static const char *const axes[] = {"x", "y", "z"};
    for (unsigned axis = 0; axis < 3; axis++) {
        u32 key = 0;
        make_str(&key, axes[axis]);
        reinterpret_cast<void (*)(void *, const void *, int)>(SEAM_CompoundTag_putInt)(tag, &key, position[axis]);
        drop_str(&key);
    }
    reinterpret_cast<BlockEntityLoadFn>(vtable[BLOCK_ENTITY_VTBL_LOAD])(entity, tag);
    reinterpret_cast<BlockEntityChangedFn>(SEAM_BlockEntity_setChanged)(entity);
    return 1;
}

void block_entity_snapshot_destroy(void *tag) {
    if (!tag) {
        return;
    }
    reinterpret_cast<void (*)(void *)>(SEAM_CompoundTag_dtor)(tag);
    s->host.heap_free(tag);
}

int block_entity_contents_equal(void *source, const int first[3], const int second[3]) {
    void *left = nullptr, *right = nullptr;
    int left_status = block_entity_snapshot_save(source, first, &left);
    int right_status = block_entity_snapshot_save(source, second, &right);
    int equal = left_status == 0 && right_status == 0;
    if (left_status > 0 && right_status > 0) {
        static const char *const axes[] = {"x", "y", "z"};
        for (unsigned axis = 0; axis < 3; axis++) {
            u32 key = 0;
            make_str(&key, axes[axis]);
            reinterpret_cast<int (*)(void *, const void *)>(SEAM_CompoundTag_remove)(left, &key);
            reinterpret_cast<int (*)(void *, const void *)>(SEAM_CompoundTag_remove)(right, &key);
            drop_str(&key);
        }
        equal = reinterpret_cast<int (*)(const void *, const void *)>(SEAM_CompoundTag_equals)(left, right);
    }
    block_entity_snapshot_destroy(left);
    block_entity_snapshot_destroy(right);
    return equal;
}
