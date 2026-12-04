#include "synchronous_file_write.h"
#include "../../hook_manager.h"
#include "../../rt.h"

namespace {
struct FileStreamSlotView {
    u8 state;
    u8 result;
    u8 error;
    u8 reserved03[9];
    void *buffer;
    u32 length;
    u8 reserved14[0x18];
    u8 mutex[0xC];
};

static_assert(offsetof(FileStreamSlotView, buffer) == 0xC);
static_assert(offsetof(FileStreamSlotView, length) == 0x10);
static_assert(offsetof(FileStreamSlotView, mutex) == 0x2C);

constinit NuMC3DS_Hook write_hook{};

int write_synchronously(void *manager, int handle, const void *bytes, u32 length, u32 flush) {
    if (handle < 0 || (!bytes && length)) {
        return 0;
    }
    auto *slot =
        reinterpret_cast<FileStreamSlotView *(*)(void *, int)>(SEAM_FileManager_lockFileStreamSlot)(manager, handle);
    if (!slot) {
        return 0;
    }
    // the synchronous read API also borrows its caller's buffer, keep the slot locked until it is detached
    void *owned_buffer = slot->buffer;
    slot->buffer = const_cast<void *>(bytes);
    slot->length = length;
    const int result = reinterpret_cast<int (*)(void *, void *, u32, int)>(SEAM_FileManager_flushBufferedFileWrite)(
        manager, slot, flush, 0);
    slot->buffer = owned_buffer;
    reinterpret_cast<void (*)(void *)>(SEAM_SdkRecursiveMutex_unlock)(slot->mutex);
    return result;
}
}  // namespace

int synchronous_file_write_install() {
    return hook_install_layer_pair(&write_hook, SEAM_FileManager_writeBufferedFileDataSync, write_synchronously,
                                   0xE92D4010u, 0xE24DD008u);
}
