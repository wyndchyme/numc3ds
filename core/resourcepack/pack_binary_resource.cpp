#include "pack_binary_resource.h"
#include "conversion/pack_asset_reader.h"
#include "../hook_manager.h"
#include "../state.h"

constinit static NuMC3DS_Hook binary_file_hook{};

using ParseBinaryFn = int (*)(void *output, const void *bytes, u32 length, int strings, int names);

static int load_binary(void *output, const char *path, int strings, int names) {
    /* use the SDK archive adapter for SD and pack paths while preserving native parser allocations and output
       ownership */
    u32 path_length = path ? text_len(path) : 0;
    if (!path || !((path_length >= 6 && !__builtin_memcmp(path, "sdmc:/", 6)) ||
                   (path_length >= 9 && !__builtin_memcmp(path, "numpack:/", 9)))) {
        return (reinterpret_cast<int (*)(void *, const char *, int, int)>(binary_file_hook.trampoline))(output, path,
                                                                                                        strings, names);
    }
    u8 *bytes = nullptr;
    u32 length = 0;
    int read = pack_asset_read_file(path, &bytes, &length);
    int result = reinterpret_cast<ParseBinaryFn>(SEAM_ResourceLoader_parseBinaryFile)(
        output, read == 1 ? bytes : nullptr, read == 1 ? length : 0, strings, names);
    if (bytes) {
        s->host.heap_free(bytes);
    }
    return result;
}

int pack_binary_resource_install() {
    return hook_install_pair(&binary_file_hook, SEAM_ResourceLoader_loadBinaryFile, load_binary, 0xE92D43F0u,
                             0xE1A04000u);
}
