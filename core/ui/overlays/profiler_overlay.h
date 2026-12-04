#ifndef NUMC3DS_PROFILER_OVERLAY_H
#define NUMC3DS_PROFILER_OVERLAY_H

int profiler_overlay_install();
int profiler_overlay_frame_metrics(unsigned *fps_tenths, unsigned *average_ms_tenths);

#endif
