#ifndef NUMC3DS_CHUNK_PIPELINE_TRACE_H
#define NUMC3DS_CHUNK_PIPELINE_TRACE_H

int chunk_pipeline_trace_install();
void chunk_pipeline_trace_preparation_queue(int lighting) asm("chunk_pipeline_trace_preparation_queue");
void chunk_pipeline_trace_available_state(void *chunk, void *source);
void chunk_pipeline_trace_generation_deferred();
void chunk_pipeline_trace_preparation_attempt(void *source, void *chunk, int ready, int dependency_x, int dependency_z,
                                              int dependency_state);

#endif
