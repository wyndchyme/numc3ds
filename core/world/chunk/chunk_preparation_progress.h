#ifndef NUMC3DS_CHUNK_PREPARATION_PROGRESS_H
#define NUMC3DS_CHUNK_PREPARATION_PROGRESS_H

int chunk_preparation_progress_install();
void chunk_preparation_progress_decoration_queued(void *chunk) asm("chunk_preparation_progress_decoration_queued");
void chunk_preparation_progress_release_dimension(const void *dimension);
void chunk_preparation_progress_tick(void *source, void *chunk);

#endif
