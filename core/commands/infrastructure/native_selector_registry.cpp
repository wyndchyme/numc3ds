#include "../../seams.h"
#include "../native_selector_registry.h"
#include "../../internal.h"

struct NativeSelectorNode {
    u8 color;
    u8 reserved[3];
    NativeSelectorNode *parent, *left, *right;
    char key;
    u8 key_padding[3];
    NativeGstdString value;
};

struct NativeSelectorMap {
    void *blocks, *free_list, *next, *end;
    NativeSelectorNode *header;
    u32 count;
    u8 reserved[4];
};

using SelectorMapCloneFn = void *(*)(NativeSelectorMap *, NativeSelectorNode *, NativeSelectorNode *);

static const char selector_keys[] = {'a', 'e', 'p', 'r'};
static const char *const selector_names[] = {"allPlayers", "allEntities", "nearestPlayer", "randomPlayer"};

int native_selector_type_supported(char type) {
    if (type >= 'A' && type <= 'Z') {
        type += 'a' - 'A';
    }
    for (unsigned index = 0; index < sizeof(selector_keys); index++) {
        if (selector_keys[index] == type) {
            return 1;
        }
    }
    return 0;
}

static NativeSelectorNode *selector_leftmost(NativeSelectorNode *node) {
    while (node && node->left) {
        node = node->left;
    }
    return node;
}
static NativeSelectorNode *selector_rightmost(NativeSelectorNode *node) {
    while (node && node->right) {
        node = node->right;
    }
    return node;
}

int native_selector_registry_load() {
    NativeSelectorMap *map = reinterpret_cast<NativeSelectorMap *>(SEAM_SelectorRegistry_map);
    NativeSelectorNode source[4];
    u32 scratch = 0;
    if (!map || !map->header) {
        return 0;
    }
    if (map->count) {
        return map->count == 4;
    }
    zero(source, sizeof(source));
    for (unsigned index = 0; index < 4; index++) {
        source[index].key = selector_keys[index];
        reinterpret_cast<StrCtor>(SEAM_StrCtor)(&source[index].value, selector_names[index], &scratch);
        scratch = 0;
        if (!source[index].value.handle) {
            goto fail;
        }
    }
    source[1].left = &source[0];
    source[0].parent = &source[1];
    source[1].right = &source[2];
    source[2].parent = &source[1];
    source[2].right = &source[3];
    source[3].parent = &source[2];
    NativeSelectorNode *root;
    root = static_cast<NativeSelectorNode *>(
        reinterpret_cast<SelectorMapCloneFn>(SEAM_CommandTargetTypeMap_cloneSubtree)(map, &source[1], map->header));
    for (unsigned index = 0; index < 4; index++) {
        if (source[index].value.handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source[index].value);
        }
    }
    if (!root) {
        return 0;
    }
    map->header->parent = root;
    map->header->left = selector_leftmost(root);
    map->header->right = selector_rightmost(root);
    map->count = 4;
    return 1;
fail:
    for (unsigned index = 0; index < 4; index++) {
        if (source[index].value.handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(&source[index].value);
        }
    }
    return 0;
}
