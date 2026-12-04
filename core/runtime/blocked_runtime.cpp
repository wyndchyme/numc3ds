#include "blocked_runtime.h"
#include "blocked_code.h"
#include "../hook_manager.h"
#include "../seams.h"
#include <3ds.h>
#include <algorithm>
#include <cstddef>

namespace {
struct PluginHeader {
    u32 magic;
    u32 version;
    u32 heap_address;
    u32 heap_bytes;
    u32 executable_bytes;
};
static_assert(offsetof(PluginHeader, heap_address) == 8);
static_assert(offsetof(PluginHeader, executable_bytes) == 16);
static_assert(sizeof(PluginHeader) == 20);

constexpr u32 plugin_magic = 0x24584733;
constexpr u32 plugin_header_bytes = 0x100;
// Luma's 3GX loader offers 2, 5, and 10 MiB regions, shared by executable and heap
constexpr u32 plugin_region_limit = 10 * 1024 * 1024;
constinit NuMC3DS_Hook menu_hook{};
constinit NuMC3DS_Hook level_hook{};

u32 readable_bytes(u32 address) {
    MemInfo memory{};
    PageInfo page{};
    if (R_FAILED(svcQueryMemory(&memory, &page, address)) || !(memory.perm & MEMPERM_READ) ||
        address < memory.base_addr || address - memory.base_addr >= memory.size) {
        return 0;
    }
    return memory.size - (address - memory.base_addr);
}

[[noreturn]] void refuse_runtime(BlockedRuntime runtime) {
    const char *message = runtime == BlockedRuntime::Asterium
                              ? "NuMC3DS: Asterium is loaded. Remove the cheat plugin and reopen Minecraft."
                              : "NuMC3DS: CrafTR Cheat Console is loaded. Remove the cheat mod and reopen Minecraft.";
    if (R_SUCCEEDED(srvInit())) {
        ERRF_ThrowResultWithMessage(MAKERESULT(RL_PERMANENT, RS_NOTSUPPORTED, RM_APPLICATION, 1), message);
        srvExit();
    }
    svcExitProcess();
}

void menu_pressed(void *screen, void *button) {
    blocked_runtime_check();
    reinterpret_cast<void (*)(void *, void *)>(menu_hook.trampoline)(screen, button);
}

// keep every argument register and stack argument intact for the Level constructor
[[gnu::naked]] void construct_level() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "vpush {d0-d7}\n"
        "bl blocked_runtime_check\n"
        "vpop {d0-d7}\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr r12, =%c0\n"
        "ldr pc, [r12, #%c1]\n"
        :
        : "i"(&level_hook), "i"(offsetof(NuMC3DS_Hook, trampoline)));
}
}  // namespace

void blocked_runtime_check() {
    constexpr u32 base = SEAM_PluginLoader_headerBase;
    if (readable_bytes(base) < sizeof(PluginHeader)) {
        return;
    }
    const auto header = *reinterpret_cast<const PluginHeader *>(base);
    if ((header.magic != plugin_magic && header.magic != 0) || header.heap_address != SEAM_PluginLoader_heapBase ||
        header.executable_bytes < plugin_header_bytes || header.executable_bytes > plugin_region_limit ||
        header.heap_bytes > plugin_region_limit - header.executable_bytes ||
        readable_bytes(base) < header.executable_bytes) {
        return;
    }
    const auto *image = reinterpret_cast<const void *>(base + plugin_header_bytes);
    const u32 image_bytes = header.executable_bytes - plugin_header_bytes;
    const auto runtime = blocked_executable(image, image_bytes);
    if (runtime != BlockedRuntime::None) {
        refuse_runtime(runtime);
    }
    if (!blocked_script_host(image, image_bytes)) {
        return;
    }
    u32 functions = 0;
    for (u32 offset = 0; offset < header.heap_bytes;) {
        const u32 address = header.heap_address + offset;
        const u32 bytes = std::min(readable_bytes(address), header.heap_bytes - offset);
        if (!bytes) {
            return;
        }
        functions |= blocked_script_functions(reinterpret_cast<const void *>(address), bytes);
        if (blocked_script_complete(functions)) {
            refuse_runtime(BlockedRuntime::CrafTR);
        }
        offset += bytes;
    }
}

int blocked_runtime_install() {
    blocked_runtime_check();
    int result =
        hook_install_layer_pair(&menu_hook, SEAM_MainMenuScreen_buttonPressed, menu_pressed, 0xE92D4070u, 0xE1A04000u);
    if (!result) {
        result = hook_install_layer_pair(&level_hook, SEAM_Level_construct, construct_level, 0xE92D4FFFu, 0xE2800004u);
    }
    return result;
}
