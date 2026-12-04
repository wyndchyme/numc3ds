#ifndef NUMC3DS_WORLD_PACK_SELECTION_H
#define NUMC3DS_WORLD_PACK_SELECTION_H

#include "pack_catalogue.h"

struct WorldPackSelection {
    PackIdentity packs[PACK_CATALOGUE_LIMIT];
    u32 count;
    int required;
};
struct WorldPackStackEntry {
    void *pack;
    u8 dependency;
    u8 padding[3];
};

int pack_selection_load(const char *directory, const char *name, WorldPackSelection *selection);
int pack_selection_save(const char *directory, const char *name, const WorldPackSelection *selection);

/* 1: present, 0: legacy world, -1: malformed or unreadable */
int world_pack_selection_load(const char *world, WorldPackSelection *selection);
int world_pack_selection_save(const char *world, const WorldPackSelection *selection);
int world_pack_selection_index(const WorldPackSelection *selection, const PackIdentity *identity);
int world_pack_selection_add(WorldPackSelection *selection, const PackIdentity *identity);
int world_pack_selection_remove(WorldPackSelection *selection, const PackIdentity *identity);
int world_pack_selection_move(WorldPackSelection *selection, const PackIdentity *identity, int direction);
void *world_pack_selection_stack(const WorldPackSelection *selection, int *missing);
int world_pack_selection_native_index(const WorldPackSelection *selection);
u32 world_pack_stack_entries(void *stack, const WorldPackStackEntry **entries);
int world_pack_selection_required_by(const WorldPackSelection *selection, void *pack);
int world_pack_missing_dependencies(void *pack);

#endif
