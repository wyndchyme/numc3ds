#include "minecart_type_registry.h"
#include "../hook_manager.h"
#include "../seams.h"

constinit static NuMC3DS_Hook initialize_hook{};

/* the native map stores {type, namespace, canonical name, legacy alias} hashes
   insert through its allocator/rebalancer before factory keys are registered */
static void initialize(void *context) {
    unsigned *tree = reinterpret_cast<unsigned *>(SEAM_EntityType_registry);
    unsigned record[4] = {0x80064u};
    unsigned sentinel = tree[4];
    unsigned parent = sentinel;
    unsigned node = sentinel ? reinterpret_cast<unsigned *>(sentinel)[1] : 0;
    int left = 1;
    while (node) {
        unsigned *entry = reinterpret_cast<unsigned *>(node);
        if (entry[4] == record[0]) {
            break;
        }
        parent = node;
        left = record[0] < entry[4];
        node = entry[left ? 2 : 3];
    }
    if (!node && sentinel) {
        using HashFn = unsigned (*)(const char *);
        HashFn hash = reinterpret_cast<HashFn>(SEAM_StringUtils_hashCode);
        record[1] = hash("minecraft");
        record[2] = hash("command_block_minecart");
        record[3] = hash("commandblockminecart");
        void *inserted;
        reinterpret_cast<void (*)(void **, void *, int, void *, const unsigned *)>(SEAM_EntityTypeRegistry_insertNode)(
            &inserted, tree, left, reinterpret_cast<void *>(parent), record);
    }
    reinterpret_cast<void (*)(void *)>(initialize_hook.trampoline)(context);
}

int minecart_type_registry_install() {
    return hook_install_pair(&initialize_hook, SEAM_EntityFactory_initialize, initialize, 0xE92D41F0u, 0xE24DD038u);
}
