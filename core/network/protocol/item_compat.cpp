#include "item/item_instance_view.h"
#include "item_compat.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"

enum {
    ITEM_VTBL_READ_SPARSE_TAGS = 51,
    ITEM_VTBL_WRITE_SPARSE_TAGS = 52,
};

using ReadItemInstanceFn = void (*)(void *, void *);
using WriteItemInstanceFn = void (*)(void *, const void *);
using ReadVarIntFn = int (*)(void *);
using WriteUnsignedVarIntFn = void (*)(void *, u32);
using ItemInstanceCtorFn = void (*)(void *, int, int, int);
using ItemInstanceDefaultCtorFn = void (*)(void *);
using ItemInstanceDtorFn = void (*)(void *);
using ItemReadSparseTagsFn = void (*)(void *, void *, void *);
using ItemWriteSparseTagsFn = void (*)(void *, const void *, void *);
using GetIdFn = int (*)(const void *);

struct BinaryDataInput {
    u32 vtable;
    void *stream;
};

struct BinaryDataOutput {
    u32 vtable;
    void *stream;
};

constinit static NuMC3DS_Hook read_item_hook{};
constinit static NuMC3DS_Hook write_item_hook{};

static void read_item_sparse_tags(void *item, void *instance, void *stream) {
    BinaryDataInput input;
    input.vtable = SEAM_ReadOnlyBinaryStream_IDataInput_vtable;
    input.stream = stream;
    if (item) {
        void **vtable = *static_cast<void ***>(item);
        reinterpret_cast<ItemReadSparseTagsFn>(vtable[ITEM_VTBL_READ_SPARSE_TAGS])(item, instance, &input);
    } else {
        reinterpret_cast<ItemReadSparseTagsFn>(SEAM_Item_readUserDataDefault)(nullptr, instance, &input);
    }
}

static void write_item_sparse_tags(void *item, const void *instance, void *stream) {
    BinaryDataOutput output;

    output.vtable = SEAM_BinaryStream_IDataOutput_vtable;
    output.stream = stream;
    void **vtable = *static_cast<void ***>(item);
    reinterpret_cast<ItemWriteSparseTagsFn>(vtable[ITEM_VTBL_WRITE_SPARSE_TAGS])(item, instance, &output);
}

static void on_read_item_instance(void *out, void *stream) {
    if (!out || !stream) {
        return;
    }

    ReadVarIntFn read_varint = reinterpret_cast<ReadVarIntFn>(SEAM_ReadOnlyBinaryStream_readVarInt);
    int id = read_varint(stream);
    if (id <= 0) {
        reinterpret_cast<ItemInstanceDefaultCtorFn>(SEAM_ItemInstance_defaultCtor)(out);
        return;
    }

    int aux_and_count = read_varint(stream);
    int count = aux_and_count & 0xFF;
    short aux = static_cast<short>(aux_and_count >> 8);

    reinterpret_cast<ItemInstanceCtorFn>(SEAM_ItemInstance_idCountAuxCtor)(out, id, count, static_cast<int>(aux));
    if (!static_cast<u8 *>(out)[4]) {
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(out);
        reinterpret_cast<ItemInstanceDefaultCtorFn>(SEAM_ItemInstance_defaultCtor)(out);
        return;
    }

    void *item;
    item = static_cast<ItemInstanceView *>(out)->item;
    read_item_sparse_tags(item, out, stream);
    if (!item) {
        reinterpret_cast<ItemInstanceDtorFn>(SEAM_ItemInstance_dtor)(out);
        reinterpret_cast<ItemInstanceDefaultCtorFn>(SEAM_ItemInstance_defaultCtor)(out);
    }
}

static void on_write_item_instance(void *stream, const void *inst) {
    if (!stream) {
        return;
    }

    WriteUnsignedVarIntFn write_uvarint =
        reinterpret_cast<WriteUnsignedVarIntFn>(SEAM_BinaryStream_writeUnsignedVarInt);

    if (!inst) {
        write_uvarint(stream, 0);
        return;
    }

    int id = reinterpret_cast<GetIdFn>(SEAM_ItemInstance_getId)(inst);
    if (id <= 0 || !static_cast<const ItemInstanceView *>(inst)->valid ||
        static_cast<const ItemInstanceView *>(inst)->count == 0) {
        write_uvarint(stream, 0);
        return;
    }

    void *item;
    item = static_cast<const ItemInstanceView *>(inst)->item;

    short aux = static_cast<s16>((static_cast<const ItemInstanceView *>(inst))->auxiliary);
    u8 count = static_cast<const ItemInstanceView *>(inst)->count;
    int aux_and_count = static_cast<int>(aux) * 256 | static_cast<int>(count);

    u32 id_zigzag = static_cast<u32>(id << 1) ^ static_cast<u32>(id >> 31);
    write_uvarint(stream, id_zigzag);

    u32 ac_zigzag = (static_cast<u32>(aux_and_count) << 1) ^ static_cast<u32>(aux_and_count >> 31);
    write_uvarint(stream, ac_zigzag);
    write_item_sparse_tags(item, inst, stream);
}

int item_compat_install() {
    zero(&read_item_hook, sizeof(read_item_hook));
    read_item_hook.target = SEAM_ReadOnlyBinaryStream_readItemInstance;
    read_item_hook.replacement = reinterpret_cast<u32>(on_read_item_instance);
    read_item_hook.expected[0] = 0xE92D4FF0u;
    read_item_hook.expected[1] = 0xE24DDF4Du;
    if (s->host.install_hook(&read_item_hook)) {
        return -87;
    }

    zero(&write_item_hook, sizeof(write_item_hook));
    write_item_hook.target = SEAM_BinaryStream_writeItemInstance;
    write_item_hook.replacement = reinterpret_cast<u32>(on_write_item_instance);
    write_item_hook.expected[0] = 0xE92D40F0u;
    write_item_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&write_item_hook)) {
        return -89;
    }

    return 0;
}
