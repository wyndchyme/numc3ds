#include "../../seams.h"
#include "entity_metadata.h"
#include "../../hook_manager.h"
#include "../../rt.h"

struct DataItemView {
    u32 vtable;
    u8 type;
    u8 reserved05;
    u16 id;
};
static_assert(offsetof(DataItemView, type) == 4, "DataItemView.type");
static_assert(offsetof(DataItemView, id) == 6, "DataItemView.id");
static_assert(sizeof(DataItemView) == 8, "DataItemView prefix");

constinit static NuMC3DS_Hook write_hook{}, read_hook{};

static void on_write_metadata(const void *item, void *stream) {
    u16 id = static_cast<const DataItemView *>(item)->id;
    if (id >= 0x2bu) {
        static const u8 sizes[] = {12, 12, 16, 16, 16, 60, 24, 24, 24};
        union {
            u64 storage[8];
            DataItemView header;
        } copy;
        u8 type = static_cast<const DataItemView *>(item)->type;
        if (type < sizeof(sizes)) {
            cp(&copy, item, sizes[type]);
            /* URL and subsequent metadata IDs differ by one, including
               bounding-box width/height, rider data, and command-block data */
            copy.header.id = id - 1u;
            reinterpret_cast<void (*)(const void *, void *)>(write_hook.trampoline)(&copy, stream);
            return;
        }
    }
    reinterpret_cast<void (*)(const void *, void *)>(write_hook.trampoline)(item, stream);
}

static void on_read_metadata(void **vector, void *stream) {
    reinterpret_cast<void (*)(void *, void *)>(read_hook.trampoline)(vector, stream);
    for (void **entry = static_cast<void **>(vector[0]); entry != vector[1]; entry++) {
        if (*entry) {
            u16 *id = &static_cast<DataItemView *>(*entry)->id;
            if (*id >= 0x2au) {
                ++*id;
            }
        }
    }
}

int entity_metadata_install() {
    if (hook_install_pair(&write_hook, SEAM_DataItem_write, on_write_metadata, 0xE92D4070u, 0xE1A05001u)) {
        return -195;
    }
    return hook_install_pair(&read_hook, SEAM_DataItem_read, on_read_metadata, 0xE92D4FF0u, 0xE24DD01Cu);
}
