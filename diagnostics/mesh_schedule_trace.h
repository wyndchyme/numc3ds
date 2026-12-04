#ifndef NUMC3DS_MESH_SCHEDULE_TRACE_H
#define NUMC3DS_MESH_SCHEDULE_TRACE_H

enum MeshAdmission { MESH_ADMITTED, MESH_DEFERRED_LIMIT, MESH_DEFERRED_RESERVE, MESH_NATIVE_REJECTED };

void mesh_schedule_trace_admission(const void *builder, unsigned queued, unsigned limit, MeshAdmission outcome);
void mesh_schedule_trace_report();
void mesh_schedule_trace_candidates(unsigned count);

#endif
