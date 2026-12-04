#ifndef NUMC3DS_RENDER_TIMING_H
#define NUMC3DS_RENDER_TIMING_H

/* splits main thread frame time into frame body (RenderFrameAndDispatchClients), client update inside it, and
   GPU wait (nngxWaitCmdlistDone). one "NuMC3DS render-cost" line every 2s w/ SD logging */
int render_timing_install();

#endif
