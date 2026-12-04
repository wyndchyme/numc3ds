#ifndef NUMC3DS_CHUNK_PREPARATION_DEPENDENCIES_H
#define NUMC3DS_CHUNK_PREPARATION_DEPENDENCIES_H

/* PlayerView::loading_stage while a dimension change loads */
enum { LOADING_STAGE_DIMENSION = 4 };
/* Level::_playerChangeDimension keeps the player loading until BlockSource::hasChunksAt(position, 32) holds, so every
   chunk within this many blocks of the arrival point gates a dimension change */
enum { DIMENSION_CHANGE_RADIUS = 32 };

/* Main-thread continuation retains each prerequisite ring until its parent can queue preparation */
int chunk_preparation_dependencies_pending(void **source, void **chunk);
int chunk_preparation_dependencies_acquire(void *source, void **chunk, int blocked[3]);
void chunk_preparation_dependencies_advance();
void chunk_preparation_dependencies_release();
void chunk_preparation_dependencies_prune(const void *builder);
void chunk_preparation_dependencies_release_dimension(const void *dimension);
unsigned chunk_preparation_dependencies_generation_positions(const void *source, int positions[8][2]);

#endif
