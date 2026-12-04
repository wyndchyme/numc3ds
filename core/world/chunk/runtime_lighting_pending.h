#ifndef NUMC3DS_RUNTIME_LIGHTING_PENDING_H
#define NUMC3DS_RUNTIME_LIGHTING_PENDING_H

struct RuntimeLightingBlockList {
    unsigned char *begin;
    unsigned char *end;
    unsigned char *capacity;
};

struct RuntimeLightingSubchunkList {
    int position[2];
    RuntimeLightingBlockList sections[16];
};

struct RuntimeLightingNode {
    unsigned int color;
    RuntimeLightingNode *parent;
    RuntimeLightingNode *left;
    RuntimeLightingNode *right;
    RuntimeLightingSubchunkList value;
};

struct RuntimeLightingPool {
    RuntimeLightingPool *previous;
    unsigned int count;
    RuntimeLightingNode *nodes;
};

struct RuntimeLightingPending {
    RuntimeLightingPool *pools;
    RuntimeLightingNode *free_nodes;
    RuntimeLightingNode *next_node;
    RuntimeLightingNode *end_nodes;
    RuntimeLightingNode *sentinel;
    unsigned int count;
    unsigned char flags[4];
};

void *runtime_lighting_pending_construct(void *manager, void *dimension);
RuntimeLightingNode *runtime_lighting_pending_create_node(
    RuntimeLightingPending *pending,
    const RuntimeLightingSubchunkList *value) asm("runtime_lighting_pending_create_node");
RuntimeLightingNode *runtime_lighting_pending_copy_tree(RuntimeLightingPending *pending,
                                                        const RuntimeLightingNode *source, RuntimeLightingNode *parent);
RuntimeLightingNode *runtime_lighting_pending_insert(void *manager,
                                                     const int position[2]) asm("runtime_lighting_pending_insert");
int runtime_lighting_manager_install_hooks();

#endif
