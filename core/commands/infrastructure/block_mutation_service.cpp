#include "../block_mutation_service.h"
#include "../../internal.h"
#include "../../world/world_views.h"

enum {
    BLOCK_VTBL_RESOURCE_NAME = 86,
};

using BlockEntityIsTypeFn = int (*)(void *, int);
using BlockEntitySetChangedFn = void (*)(void *);
using SkullBlockEntitySetTypeFn = void (*)(void *, int);
using BlockSourceGetLevelFn = void *(*)(void *);
using BlockSourceGetBlockEntityFn = void *(*)(void *, const int *);

static int set_raw(void *source, const int position[3], unsigned char id, unsigned char data, int flags) {
    return (reinterpret_cast<SetBlockIdDataFn>(SEAM_BlockSource_setBlockAndDataIdData))(
        source, const_cast<int *>(position), &id, data, flags, nullptr);
}

static int is_skull(unsigned char id) {
    void *block = block_by_name("skull");
    return block && *(static_cast<unsigned char *>(block) + 4) == id;
}

unsigned char command_block_read_id(void *source, const int position[3]) {
    unsigned char id = 0;
    reinterpret_cast<GetBlockIdFn>(SEAM_BlockSource_getBlockId)(&id, source, const_cast<int *>(position));
    return id;
}

unsigned char command_block_read_data(void *source, const int position[3]) {
    unsigned char block[2] = {0, 0};
    reinterpret_cast<GetBlockIdAndDataFn>(SEAM_BlockSource_getBlockIdAndData)(block, source,
                                                                              const_cast<int *>(position));
    return block[1];
}

int command_block_is_empty(void *source, const int position[3]) {
    return (reinterpret_cast<int (*)(void *, const int *)>(SEAM_BlockSource_isEmptyBlock))(source, position);
}

int command_source_has_block(void *source, const int position[3]) {
    return source && reinterpret_cast<int (*)(void *, const int *)>(SEAM_BlockSource_hasBlock)(source, position);
}

int command_source_has_chunks(void *source, const int minimum[3], const int maximum[3]) {
    return source && reinterpret_cast<int (*)(void *, const int *, const int *)>(SEAM_BlockSource_hasChunksAt)(
                         source, minimum, maximum);
}

int command_source_height(void *source) {
    return source ? static_cast<BlockSourceView *>(source)->height : 0;
}

void command_block_description_name(unsigned char id, unsigned char data, char *out, unsigned capacity) {
    void *block = reinterpret_cast<void **>(SEAM_BlockRegistry_byNumericId)[id];
    u32 name = 0;
    const char *text = nullptr;
    if (!out || !capacity) {
        return;
    }
    out[0] = 0;
    if (block) {
        void **vtable = *static_cast<void ***>(block);
        if (vtable && vtable[BLOCK_VTBL_RESOURCE_NAME]) {
            reinterpret_cast<void (*)(void *, void *, unsigned char)>(vtable[BLOCK_VTBL_RESOURCE_NAME])(&name, block,
                                                                                                        data);
        }
    }
    if (name) {
        cp(&text, &name, sizeof(text));
    }
    if (text && text[0]) {
        copy_text(out, text, capacity - 1);
    } else {
        unsigned length = 0;
        append(out, capacity, &length, "#");
        append_int(out, capacity, &length, id);
    }
    if (name) {
        drop_str(&name);
    }
}

int command_block_set(void *source, const int position[3], unsigned char id, unsigned char data) {
    if (!source || !position) {
        return 0;
    }
    if (!is_skull(id)) {
        return set_raw(source, position, id, data, 3);
    }
    set_raw(source, position, id, data, 4);
    void *entity = reinterpret_cast<BlockSourceGetBlockEntityFn>(SEAM_BlockSource_getBlockEntity)(source, position);
    if (!entity || !reinterpret_cast<BlockEntityIsTypeFn>(SEAM_BlockEntity_isType)(entity, 6)) {
        return 0;
    }
    reinterpret_cast<BlockEntitySetChangedFn>(SEAM_BlockEntity_setChanged)(entity);
    reinterpret_cast<SkullBlockEntitySetTypeFn>(SEAM_SkullBlockEntity_setSkullType)(entity, data);
    *reinterpret_cast<int *>(static_cast<unsigned char *>(entity) + SEAM_SkullBlockEntity_rotationOffset) = 0;
    set_raw(source, position, id, 1, 3);
    return 1;
}

void command_block_update_neighbors(void *source, const int position[3]) {
    if (source && position) {
        reinterpret_cast<void (*)(void *, const int *)>(SEAM_BlockSource_updateNeighborsAt)(source, position);
    }
}

void command_block_destroy(void *source, const int position[3], int drops) {
    if (!source || !position) {
        return;
    }
    void *level = reinterpret_cast<BlockSourceGetLevelFn>(SEAM_BlockSource_getLevel)(source);
    if (level) {
        reinterpret_cast<LevelDestroyBlockFn>(SEAM_Level_destroyBlock)(level, source, position, drops);
    }
}
