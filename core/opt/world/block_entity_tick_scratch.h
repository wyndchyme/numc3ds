#ifndef NUMC3DS_BLOCK_ENTITY_TICK_SCRATCH_H
#define NUMC3DS_BLOCK_ENTITY_TICK_SCRATCH_H

struct BlockEntityTickScratch {
    unsigned char *data;
    unsigned capacity;
    BlockEntityTickScratch *previous;
};

void block_entity_tick_scratch_begin(BlockEntityTickScratch *scratch);
void block_entity_tick_scratch_end(BlockEntityTickScratch *scratch);
int block_entity_tick_scratch_install();

#endif
