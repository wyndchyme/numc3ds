#include <3ds/types.h>
#include "../core/seams.h"
#include "../include/numc3ds_abi.h"
#include "../core/runtime/game_heap.h"

enum {
    NATIVE_FILE_SIZE = NUMC3DS_NATIVE_FILE_SIZE,
    RESOURCE_LOADER_RAW = 6,
    ARM_ABSOLUTE_JUMP = 0xE51FF004,
    RESOURCE_LOADER_ORIGINAL = 0xEBFFDFE8,
    CUR_PROCESS_HANDLE = 0xFFFF8001,
};

using GameFunction = void (*)(void *game, int reload_existing_atlases);
using ResourceLocationCtorFn = void (*)(void *location, const char *path, u32 loader);
using ResourceReadDispatchFn = void (*)(void *location, u32 *resource_handle);
using ReaderCtorFn = void (*)(void *reader);
using ReaderAttachFn = int (*)(void *reader, u32 resource_handle);
using ReaderSizeFn = u32 (*)(void *reader);
using ReaderReadFn = int (*)(void *reader, void *destination, u32 size);
using ReaderCleanupFn = void (*)(void *reader);
using GameHeapFreeFn = void (*)(void *allocation, int selector);

static const char native_path[] = "numc3ds/native.bin";

[[gnu::section(".patch_targets"), gnu::used, gnu::noinline, gnu::naked]] void numc3ds_levelchunk_metadata_write_patch(
    ) asm("numc3ds_levelchunk_metadata_write_patch");
[[gnu::section(".patch_targets"), gnu::used, gnu::noinline, gnu::naked]] void numc3ds_levelchunk_metadata_write_patch(
    ) {
    __asm__ volatile(
        "ldrb r0, [r5, #1]\n"
        "cmp r0, r10\n"
        "beq 1f\n"
        "ldr r0, [sp, #0xc]\n"
        "b " NUMC3DS_SEAM_ASM(SEAM_LevelChunk_setBlockData_changedResume) "\n"
        "1:\n"
        "b " NUMC3DS_SEAM_ASM(SEAM_LevelChunk_setBlockData_unchangedResume) "\n");
}

#include "../diagnostics/bootstrap_output.h"

static Result svc_make_process_rwx() {
    register u32 r0 __asm__("r0") = CUR_PROCESS_HANDLE;
    register u32 r1 __asm__("r1") = 1;
    register u32 r2 __asm__("r2") = 0;
    register u32 r3 __asm__("r3") = 0;
    __asm__ volatile(
        "push {lr}\n"
        "svc 0xB3\n"
        "pop {lr}"
        : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3)
        :
        : "r12", "cc", "memory");
    return static_cast<Result>(r0);
}

#include "executable_memory.h"

static void sync_code_cache(u32, u32) {
    __asm__ volatile(
        "svc 0x92\n"
        "svc 0x94\n"
        :
        :
        : "r0", "r1", "r2", "r3", "r12", "cc", "memory");
}

static Result make_process_rwx(u32 address, u32 size) {
    Result res = svc_make_process_rwx();
    if (res < 0) {
        return res;
    }
    return protect_executable_memory(address, size);
}

static int write_game_code(u32 address, const u32 *words, u32 count) {
    volatile u32 *target = reinterpret_cast<volatile u32 *>(address);
    for (u32 index = 0; index < count; index++) {
        target[index] = words[index];
    }
    sync_code_cache(address, count * sizeof(u32));
    return 0;
}

static int disarm_bootstrap_hook() {
    const u32 original = RESOURCE_LOADER_ORIGINAL;

    if (make_process_rwx(SEAM_Process_imageBase, SEAM_Process_textRoundedBytes) < 0) {
        return -1;
    }
    return write_game_code(SEAM_MinecraftGame_resourceLoaderHook, &original, 1);
}

static void *host_heap_alloc(u32 size) {
    return game_heap_try_allocate_default(size, 4, 0);
}

static void host_heap_free(void *allocation) {
    if (allocation) {
        reinterpret_cast<GameHeapFreeFn>(SEAM_Heap_free)(allocation, -1);
    }
}

static numc3ds_s32 host_install_hook(NuMC3DS_Hook *hook) {
    u32 replacement[2];

    if (!hook || !hook->target || !hook->replacement || (hook->target & 3)) {
        return -1;
    }
    u32 *target;
    target = reinterpret_cast<u32 *>(hook->target);
    if (target[0] != hook->expected[0] || target[1] != hook->expected[1]) {
        return -2;
    }
    u32 *trampoline = static_cast<u32 *>(host_heap_alloc(16));
    if (!trampoline) {
        return -3;
    }
    if (make_process_rwx(reinterpret_cast<u32>(trampoline), 16u) < 0) {
        host_heap_free(trampoline);
        return -4;
    }
    hook->original[0] = target[0];
    hook->original[1] = target[1];
    trampoline[0] = target[0];
    trampoline[1] = target[1];
    trampoline[2] = ARM_ABSOLUTE_JUMP;
    trampoline[3] = hook->target + 8;
    hook->trampoline = reinterpret_cast<u32>(trampoline);
    replacement[0] = ARM_ABSOLUTE_JUMP;
    replacement[1] = hook->replacement;
    if (write_game_code(hook->target, replacement, 2) != 0) {
        host_heap_free(trampoline);
        hook->trampoline = 0;
        return -5;
    }
    return 0;
}

static numc3ds_s32 host_remove_hook(NuMC3DS_Hook *hook) {
    u32 original[2];
    if (!hook || !hook->target || !hook->trampoline) {
        return -1;
    }
    u32 *target;
    target = reinterpret_cast<u32 *>(hook->target);
    if (target[0] != ARM_ABSOLUTE_JUMP || target[1] != hook->replacement) {
        return -2;
    }
    original[0] = hook->original[0];
    original[1] = hook->original[1];
    if (write_game_code(hook->target, original, 2) != 0) {
        return -3;
    }
    host_heap_free(reinterpret_cast<void *>(hook->trampoline));
    hook->trampoline = 0;
    return 0;
}

static int validate_and_relocate(void *module_file, void **image_out, u32 *image_size_out,
                                 NuMC3DS_ModuleEntry *entry_out) {
    NuMC3DS_ModuleHeader *header = static_cast<NuMC3DS_ModuleHeader *>(module_file);
    unsigned char *file = static_cast<unsigned char *>(module_file);

    if (header->magic != NUMC3DS_MODULE_MAGIC || header->format_version != NUMC3DS_MODULE_FORMAT_VERSION ||
        header->header_size != sizeof(NuMC3DS_ModuleHeader) || header->required_host_abi != NUMC3DS_HOST_ABI_VERSION ||
        header->image_offset < header->header_size || header->image_offset > NATIVE_FILE_SIZE ||
        header->image_size < sizeof(u32) || header->image_size > NATIVE_FILE_SIZE - header->image_offset ||
        (header->image_offset & 3) || (header->entry_offset & 3) ||
        header->entry_offset > header->image_size - sizeof(u32) ||
        header->relocation_offset < header->image_offset + header->image_size || (header->relocation_offset & 3) ||
        header->relocation_offset > NATIVE_FILE_SIZE ||
        header->relocation_count > (NATIVE_FILE_SIZE - header->relocation_offset) / 4) {
        return -1;
    }

    unsigned char *image = file + header->image_offset;
    u32 *relocations = reinterpret_cast<u32 *>(file + header->relocation_offset);
    u32 index;
    for (index = 0; index < header->relocation_count; index++) {
        u32 offset = relocations[index];
        if (offset > header->image_size - sizeof(u32) || (offset & 3) || (index && offset <= relocations[index - 1]) ||
            *reinterpret_cast<u32 *>(image + offset) > header->image_size) {
            return -2;
        }
    }

    /* Validate the whole table before any relocation can change code or data */
    for (index = 0; index < header->relocation_count; index++) {
        u32 offset = relocations[index];
        *reinterpret_cast<u32 *>(image + offset) += reinterpret_cast<u32>(image);
    }

    *image_out = image;
    *image_size_out = header->image_size;
    *entry_out = reinterpret_cast<NuMC3DS_ModuleEntry>(image + header->entry_offset);
    return 0;
}

static void continue_client_resource_load(void *game, int call_original) {
    if (call_original) {
        reinterpret_cast<GameFunction>(SEAM_MinecraftGame_loadClientResources)(game, 0);
    }
}

[[gnu::noinline, gnu::used]] void numc3ds_bootstrap_impl(void *game, int call_original) asm("numc3ds_bootstrap_impl");
[[gnu::noinline, gnu::used]] void numc3ds_bootstrap_impl(void *game, int call_original) {
#if NUMC3DS_BOOTSTRAP_ONLY
    continue_client_resource_load(game, call_original);
    return;
#else
    ResourceLocationCtorFn resource_location_ctor =
        reinterpret_cast<ResourceLocationCtorFn>(SEAM_ResourceLocation_ctor);
    ResourceReadDispatchFn resource_read = reinterpret_cast<ResourceReadDispatchFn>(SEAM_ResourceRead_dispatch);
    ReaderCtorFn reader_ctor = reinterpret_cast<ReaderCtorFn>(SEAM_ResourceFile_constructor);
    ReaderAttachFn reader_attach = reinterpret_cast<ReaderAttachFn>(SEAM_ResourceFile_open);
    ReaderSizeFn reader_size = reinterpret_cast<ReaderSizeFn>(SEAM_ResourceFile_getSize);
    ReaderReadFn reader_read = reinterpret_cast<ReaderReadFn>(SEAM_ResourceFile_read);
    ReaderCleanupFn reader_close = reinterpret_cast<ReaderCleanupFn>(SEAM_ResourceFile_close);
    ReaderCleanupFn reader_destroy = reinterpret_cast<ReaderCleanupFn>(SEAM_ResourceFile_destructor);
    u32 location[5];
    u32 reader[6];
    u32 resource_handle = SEAM_default_resource_handle;
    NuMC3DS_HostAbi host;

    if (disarm_bootstrap_hook() != 0) {
        DEBUG_MESSAGE(msg_rwx);
        continue_client_resource_load(game, call_original);
        return;
    }

    resource_location_ctor(location, native_path, RESOURCE_LOADER_RAW);
    reader_ctor(reader);
    resource_read(location, &resource_handle);
    if (!reader_attach(reader, resource_handle)) {
        DEBUG_MESSAGE(msg_open);
        reader_destroy(reader);
        continue_client_resource_load(game, call_original);
        return;
    }
    if (reader_size(reader) != NATIVE_FILE_SIZE) {
        DEBUG_MESSAGE(msg_size);
        reader_close(reader);
        reader_destroy(reader);
        continue_client_resource_load(game, call_original);
        return;
    }

    void *module_file = host_heap_alloc(NATIVE_FILE_SIZE);
    if (!module_file) {
        DEBUG_MESSAGE(msg_alloc);
        reader_close(reader);
        reader_destroy(reader);
        continue_client_resource_load(game, call_original);
        return;
    }
    if (!reader_read(reader, module_file, NATIVE_FILE_SIZE)) {
        DEBUG_MESSAGE(msg_read);
        reader_close(reader);
        reader_destroy(reader);
        host_heap_free(module_file);
        continue_client_resource_load(game, call_original);
        return;
    }
    reader_close(reader);
    reader_destroy(reader);

    void *image;
    u32 image_size;
    NuMC3DS_ModuleEntry entry;
    int validation = validate_and_relocate(module_file, &image, &image_size, &entry);
    if (validation != 0) {
        DEBUG_MESSAGE(validation == -1 ? msg_header : msg_reloc);
        host_heap_free(module_file);
        continue_client_resource_load(game, call_original);
        return;
    }
    if (make_process_rwx(reinterpret_cast<u32>(module_file), NATIVE_FILE_SIZE) < 0) {
        DEBUG_MESSAGE(msg_rwx);
        host_heap_free(module_file);
        continue_client_resource_load(game, call_original);
        return;
    }
    sync_code_cache(reinterpret_cast<u32>(module_file), NATIVE_FILE_SIZE);
    host.magic = NUMC3DS_HOST_MAGIC;
    host.abi_version = NUMC3DS_HOST_ABI_VERSION;
    host.struct_size = sizeof(host);
    host.module_base = reinterpret_cast<u32>(image);
    host.module_size = image_size;
    host.minecraft_game = game;
    host.heap_alloc = host_heap_alloc;
    host.heap_free = host_heap_free;
    host.debug_string = host_debug_string;
    host.install_hook = host_install_hook;
    host.remove_hook = host_remove_hook;

    if (entry(&host) != 0) {
        DEBUG_MESSAGE(msg_entry);
        host_heap_free(module_file);
    }
    continue_client_resource_load(game, call_original);
#endif
}

[[gnu::section(".entry")]] void numc3ds_bootstrap(void *game) asm("numc3ds_bootstrap");
[[gnu::section(".entry")]] void numc3ds_bootstrap(void *game) {
    numc3ds_bootstrap_impl(game, 1);
}

[[gnu::naked, gnu::section(".entry")]] void numc3ds_bootstrap_before_skin_repository() asm(
    "numc3ds_bootstrap_before_skin_repository");
[[gnu::naked, gnu::section(".entry")]] void numc3ds_bootstrap_before_skin_repository() {
    __asm__ volatile(
        "push {r0-r3, r12, lr}\n"
        "mov r0, r4\n"
        "mov r1, #0\n"
        "bl numc3ds_bootstrap_impl\n"
        "pop {r0-r3, r12, lr}\n"
        "ldr ip, =" NUMC3DS_SEAM_ASM(SEAM_SkinRepository_ctor) "\n"
        "bx ip\n");
}
