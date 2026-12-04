#include "dlc_trace.h"
#include "sd_logger.h"
#include "../core/hook_manager.h"
#include "../core/seams.h"
#include "../core/skin/skin_picker_hooks.h"
#include "../core/state.h"
#include "../core/util/string_util.h"
#include <3ds/types.h>

namespace {
constexpr unsigned record_capacity = 160;
constinit NuMC3DS_Hook skin_row_hook{};

void log_result(const char *operation, const char *first_key, u32 first, const char *second_key, u32 second) {
    char line[record_capacity];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS dlc ");
    append(line, sizeof(line), &length, operation);
    append(line, sizeof(line), &length, first_key);
    append_u32_checked(line, sizeof(line), first);
    length = text_len(line);
    append(line, sizeof(line), &length, second_key);
    append_u32_checked(line, sizeof(line), second);
    length = text_len(line);
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}

Result query_mount_memory(s32 *bytes, u32 title, u32 content, u32 max_files, u32 max_directories, bool cache) {
    using Query = Result (*)(s32 *, u32, u32, u32, u32, bool);
    const Result result = reinterpret_cast<Query>(SEAM_GetAddOnContentRequiredMemorySize)(
        bytes, title, content, max_files, max_directories, cache);
    if (sd_logger_enabled()) {
        log_result("query", " unique-id=", title, " result=", static_cast<u32>(result));
    }
    return result;
}

Result mount_content(const char *archive, u32 title, u32 content, u32 max_files, u32 max_directories, void *memory,
                     u32 bytes, bool cache) {
    using Mount = Result (*)(const char *, u32, u32, u32, u32, void *, u32, bool);
    const Result result = reinterpret_cast<Mount>(SEAM_MountAddOnContent)(
        archive, title, content, max_files, max_directories, memory, bytes, cache);
    if (sd_logger_enabled()) {
        log_result("mount", " unique-id=", title, " result=", static_cast<u32>(result));
    }
    return result;
}

void add_skin_row(void *screen, u32 index, u32 type, u32 owned, u32 previous_rows) {
    if (type == SKIN_REPOSITORY_DLC && sd_logger_enabled()) {
        log_result("skin-picker", " pack-index=", index, " owned=", owned != 0);
    }
    reinterpret_cast<void (*)(void *, u32, u32, u32, u32)>(skin_row_hook.trampoline)(
        screen, index, type, owned, previous_rows);
}
}  // namespace

int dlc_trace_install() {
    int result = hook_manager_patch_call(SEAM_StartMenu_queryAddOnContentCall, 0xEB07342Eu,
                                         reinterpret_cast<u32>(query_mount_memory));
    if (result) {
        return result;
    }
    result = hook_manager_patch_call(SEAM_StartMenu_mountAddOnContentCall, 0xEB073361u,
                                     reinterpret_cast<u32>(mount_content));
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&skin_row_hook, SEAM_SelectSkinScreen_addSkinPackRow, add_skin_row, 0xE92D4FF0u,
                                   0xE3710001u);
}
