#ifndef NUMC3DS_CHUNK_GENERATION_TASKS_H
#define NUMC3DS_CHUNK_GENERATION_TASKS_H

/* MCPE 1.2.13 ChunkSource generation task scheduling: capped, re-sorted
   dispatch of chunk load tasks through LevelChunkBuilderData, install after
   player_chunk_region, whose PlayerChunkSource constructor hook this layers on */
int chunk_generation_tasks_install();
void chunk_generation_tasks_resume_idle(const void *source);
void chunk_generation_tasks_counts(const void *source, unsigned *pending, unsigned *active);

#endif
