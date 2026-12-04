#include "runtime_lighting_pending.h"
#include "../../seams.h"
#include "../../util/string_util.h"
#include "initial_lighting_neighbors.h"

enum {
    LIGHTING_MANAGER_DIMENSION = 0x40,
};

static_assert(sizeof(RuntimeLightingBlockList) == 12, "MC3DS 1.9.19 packed-position vector");
static_assert(sizeof(RuntimeLightingSubchunkList) == 0xC8, "Sixteen pending section vectors and chunk key");
static_assert(sizeof(RuntimeLightingNode) == 0xD8, "MC3DS 1.9.19 pending tree node with sixteen sections");
static_assert(sizeof(RuntimeLightingPending) == 0x1C, "MC3DS 1.9.19 pending tree header");

using AllocateFn = void *(*)(unsigned int, int);
using CopyListFn = void (*)(RuntimeLightingBlockList *, const RuntimeLightingBlockList *);
using InsertNodeFn = void (*)(RuntimeLightingNode **, RuntimeLightingPending *, int, RuntimeLightingNode *,
                              const RuntimeLightingSubchunkList *);

static RuntimeLightingNode *allocate_node(RuntimeLightingPending *pending) {
    RuntimeLightingNode *node = pending->free_nodes;
    if (node) {
        pending->free_nodes = node->right;
        return node;
    }
    if (pending->next_node == pending->end_nodes) {
        unsigned int count = 1;
        if (pending->pools) {
            unsigned int previous = pending->pools->count;
            count = previous + (previous >> 1) + (previous >> 3);
            if (count < previous + 1) {
                count = previous + 1;
            }
        }
        RuntimeLightingPool *pool = static_cast<RuntimeLightingPool *>(
            reinterpret_cast<AllocateFn>(SEAM_gstd_allocator_allocate)(sizeof(RuntimeLightingPool), 0));
        pool->nodes = static_cast<RuntimeLightingNode *>(
            reinterpret_cast<AllocateFn>(SEAM_gstd_allocator_allocate)(count * sizeof(RuntimeLightingNode), 0));
        pool->previous = pending->pools;
        pool->count = count;
        pending->pools = pool;
        pending->next_node = pool->nodes;
        pending->end_nodes = pool->nodes + count;
    }
    return pending->next_node++;
}

void *runtime_lighting_pending_construct(void *manager, void *dimension) {
    zero(manager, 0x48);
    RuntimeLightingPending *pending = static_cast<RuntimeLightingPending *>(manager);
    pending->flags[0] = 1;
    pending->flags[1] = 1;
    RuntimeLightingNode *sentinel = allocate_node(pending);
    zero(sentinel, sizeof(RuntimeLightingNode));
    sentinel->left = sentinel;
    sentinel->right = sentinel;
    pending->sentinel = sentinel;
    *reinterpret_cast<void **>(static_cast<unsigned char *>(manager) + LIGHTING_MANAGER_DIMENSION) = dimension;
    initial_lighting_neighbors_register(dimension);
    return manager;
}

RuntimeLightingNode *runtime_lighting_pending_create_node(
    RuntimeLightingPending *pending,
    const RuntimeLightingSubchunkList *value) asm("runtime_lighting_pending_create_node");
RuntimeLightingNode *runtime_lighting_pending_create_node(RuntimeLightingPending *pending,
                                                          const RuntimeLightingSubchunkList *value) {
    RuntimeLightingNode *node = allocate_node(pending);
    node->color = 0;
    node->parent = nullptr;
    node->left = nullptr;
    node->right = nullptr;
    node->value.position[0] = value->position[0];
    node->value.position[1] = value->position[1];
    for (unsigned int i = 0; i < 16; i++) {
        reinterpret_cast<CopyListFn>(SEAM_LevelLightWorkVector_copyConstruct)(&node->value.sections[i],
                                                                              &value->sections[i]);
    }
    return node;
}

RuntimeLightingNode *runtime_lighting_pending_copy_tree(RuntimeLightingPending *pending,
                                                        const RuntimeLightingNode *source,
                                                        RuntimeLightingNode *parent) {
    RuntimeLightingNode *root = nullptr;
    while (source) {
        RuntimeLightingNode *node = runtime_lighting_pending_create_node(pending, &source->value);
        parent->left = node;
        node->parent = parent;
        if (!root) {
            root = node;
        }
        node->color = source->color;
        node->right = runtime_lighting_pending_copy_tree(pending, source->right, node);
        parent = node;
        source = source->left;
    }
    parent->left = nullptr;
    return root;
}

RuntimeLightingNode *runtime_lighting_pending_insert(void *manager,
                                                     const int position[2]) asm("runtime_lighting_pending_insert");
RuntimeLightingNode *runtime_lighting_pending_insert(void *manager, const int position[2]) {
    RuntimeLightingPending *pending = static_cast<RuntimeLightingPending *>(manager);
    RuntimeLightingSubchunkList value;
    value.position[0] = position[0];
    value.position[1] = position[1];
    RuntimeLightingNode *parent = pending->sentinel;
    RuntimeLightingNode *node = parent->parent;
    int left = 1;
    while (node) {
        int x = node->value.position[0];
        int z = node->value.position[1];
        if (value.position[0] == x && value.position[1] == z) {
            return node;
        }
        left = value.position[1] < z || (value.position[1] == z && value.position[0] < x);
        parent = node;
        node = left ? node->left : node->right;
    }
    zero(value.sections, sizeof(value.sections));
    RuntimeLightingNode *inserted;
    reinterpret_cast<InsertNodeFn>(SEAM_RuntimeLightingManager_levelChunksToLight_insertNode)(&inserted, pending, left,
                                                                                              parent, &value);
    return inserted;
}
