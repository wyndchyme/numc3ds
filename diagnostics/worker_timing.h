#ifndef NUMC3DS_WORKER_TIMING_H
#define NUMC3DS_WORKER_TIMING_H
struct WorkerTimingSpan {
    unsigned started, generation;
};

WorkerTimingSpan worker_step_begin();
void worker_step_end(unsigned entry, WorkerTimingSpan span);

int worker_timing_install();
void worker_completion_sample(unsigned *milliseconds, unsigned *maximum);
void worker_execution_sample(unsigned *milliseconds, unsigned *maximum, unsigned *entry);
void worker_execution_report();

#endif
