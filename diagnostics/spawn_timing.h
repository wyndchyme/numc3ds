#ifndef NUMC3DS_SPAWN_TIMING_H
#define NUMC3DS_SPAWN_TIMING_H

/* Splits the natural spawning tick (CMobFactory__tick) into mob recounts and
   mob cluster attempts, reports one "NuMC3DS spawn-cost" line per second
   while SD logging is enabled */
int spawn_timing_install();

#endif
