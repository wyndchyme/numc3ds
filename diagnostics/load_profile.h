#ifndef NUMC3DS_LOAD_PROFILE_H
#define NUMC3DS_LOAD_PROFILE_H

/* times native boot stages (loader thread + splash), fs calls, world list / edit / load steps, level.dat + chunk
   record reads/saves, mob spawns. stages log "NuMC3DS load-stage", repeated ones get summed by load_profile_report as
   "NuMC3DS load-sum". 100ms+ main thread frame gap logs "NuMC3DS frame-gap" then the sums. SD logging only */
int load_profile_install();
void load_profile_report();

/* a named step measured by its caller, logged as a load-stage line */
void load_profile_mark(const char *name, unsigned started_ms);
unsigned load_profile_now_ms();
void load_profile_romfs_cache(const char *archive, unsigned bytes);

#endif
