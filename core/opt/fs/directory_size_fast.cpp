#include "directory_size_fast.h"
#include "../../state.h"
#include "../../hook_manager.h"
#include "../../seams.h"

/* _readDirectoryEntries (0x0018A8F8) opens every file just to get its size even though the DirectoryEntry
   already has it (entrySize, entry+0x220). that was ~5.5s at boot for the 164 server entity defs. so skip the open
   (stream stays as constructed, native failed-open path destroys it fine) and use the entry size
   path buffer is at sp+0x230, stream at sp+0x330, so the size is a fixed offset from either
   checked with native calls restored: opened size always matched entrySize */

using u64 = unsigned long long;

enum {
    ENTRY_SIZE_FROM_STREAM = 0x330 - 0x228,
    MANAGER_LATCHED = 0x220,
    MANAGER_LATCHED_RESULT = 0x228,
};

/* Mount 2 and the default mount return the latched error during flushing, a concurrent state change can
   report one entry with an unknown size */
static int latched(const u8 *manager, int mount, u32 *result) {
    if ((mount == 2 || mount == -1) && manager[MANAGER_LATCHED]) {
        *result = *reinterpret_cast<const u32 *>(manager + MANAGER_LATCHED_RESULT);
        return 1;
    }
    return 0;
}

static u32 open_entry(const u8 *manager, int mount, u8 *stream, const char *) {
    u32 result;
    if (latched(manager, mount, &result)) {
        return result;
    }
    for (u32 offset = 8; offset < 0x18; offset += 4) {
        *reinterpret_cast<u32 *>(stream + offset) = 0;
    }
    return 0;
}

static u32 entry_size(const u8 *manager, int mount, const u8 *stream, u64 *size) {
    u32 result;
    if (latched(manager, mount, &result)) {
        return result;
    }
    *size = *reinterpret_cast<const u64 *>(stream - ENTRY_SIZE_FROM_STREAM);
    return 0;
}

int directory_size_fast_install_calls() {
    int result = hook_manager_patch_call(SEAM_FileManager_readDirectoryEntries_openCall, 0xEBFFFC50u,
                                         reinterpret_cast<u32>(open_entry));
    if (result) {
        return result;
    }
    return hook_manager_patch_call(SEAM_FileManager_readDirectoryEntries_sizeCall, 0xEBFFF85Fu,
                                   reinterpret_cast<u32>(entry_size));
}
