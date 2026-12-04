#include "runtime/atomic_transition.h"
#include <atomic>
#include "../../diagnostics/resourcepack/service_trace.h"
#include "resource_read_cache.h"
#include "../commands/native_types.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../../diagnostics/network_debug.h"
#include "../runtime/thread_identity.h"
#include "../util/console_model.h"

enum { CACHE_BYTES = 2 * 1024 * 1024, OLD3DS_CACHE_BYTES = 256 * 1024, CACHE_ENTRIES = 256 };
struct ResourceRead {
    ResourceRead *next;
    void *pack;
    NativeGstdString content;
    char name[];
};

constinit static NuMC3DS_Hook definitions_hook{}, directory_read_hook{};
constinit static ResourceRead *reads{};
constinit static std::atomic<void *> owner{};
constinit static u32 bytes{}, count{}, hits{};

int resource_read_cache_read(void *pack, const void *name, void *output) {
    if (!owner || owner != runtime_thread_identity() || !name || !output) {
        return 0;
    }
    const char *path;
    u32 length;
    if (!native_string_view(static_cast<const NativeGstdString *>(name), &path, &length)) {
        return 0;
    }
    for (ResourceRead *read = reads; read; read = read->next) {
        if (read->pack == pack && streq(path, read->name)) {
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(output, &read->content);
            hits++;
            return 1;
        }
    }
    return 0;
}

void resource_read_cache_store(void *pack, const void *name, const void *output) {
    if (!owner || owner != runtime_thread_identity() || count == CACHE_ENTRIES) {
        return;
    }
    const char *path, *content;
    u32 path_length, length;
    const u32 limit = console_is_old3ds() ? OLD3DS_CACHE_BYTES : CACHE_BYTES;
    if (!native_string_view(static_cast<const NativeGstdString *>(name), &path, &path_length) ||
        !native_string_view(static_cast<const NativeGstdString *>(output), &content, &length) || !length ||
        bytes >= limit || path_length >= limit - bytes || length > limit - bytes - path_length - 1 ||
        *reinterpret_cast<const s32 *>(content - 12) < 0) {
        return;
    }
    ResourceRead *read = static_cast<ResourceRead *>(s->host.heap_alloc(sizeof(*read) + path_length + 1));
    if (!read) {
        return;
    }
    u32 scratch = 0;
    read->pack = pack;
    cp(read->name, path, path_length + 1);
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&read->content, "", &scratch);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(&read->content, output);
    read->next = reads;
    reads = read;
    bytes += path_length + 1 + length;
    count++;
}

static void load_definitions(void *group, void *context) {
    int acquired = numc3ds::try_transition(owner, nullptr, runtime_thread_identity());
    /* native loading reads each definition once for its identifier and again for its components, keep shared strings
       only for this loading pass */
    reinterpret_cast<void (*)(void *, void *)>(definitions_hook.trampoline)(group, context);
    if (!acquired) {
        return;
    }
    while (reads) {
        ResourceRead *read = reads;
        reads = read->next;
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&read->content);
        s->host.heap_free(read);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_resource_read_cache_definition_reads_reused(count, hits, bytes));
    bytes = count = hits = 0;
    std::atomic_store_explicit(&owner, nullptr, std::memory_order_release);
}

static void read_directory_resource(void *pack, void *name, void *output) {
    if (resource_read_cache_read(pack, name, output)) {
        return;
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(directory_read_hook.trampoline)(pack, name, output);
    resource_read_cache_store(pack, name, output);
}

int resource_read_cache_install() {
    int result = hook_install_pair(&definitions_hook, SEAM_EntityDefinitionGroup_loadResources, load_definitions,
                                   0xE92D4FF3u, 0xE24DDFE9u);
    if (result) {
        return result;
    }
    return hook_install_pair(&directory_read_hook, SEAM_DirectoryResourcePack_readResource, read_directory_resource,
                             0xE92D4FF0u, 0xE1A05000u);
}
