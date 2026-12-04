#ifndef NUMC3DS_TERRAIN_RENDER_TIMING_H
#define NUMC3DS_TERRAIN_RENDER_TIMING_H

enum { TERRAIN_TIMING_NATIVE, TERRAIN_TIMING_COARSE, TERRAIN_TIMING_FINE };
enum { TERRAIN_CACHE_RECORD_MISSING, TERRAIN_CACHE_IDENTITY_CHANGED, TERRAIN_CACHE_BOUNDS_MISSING };
void terrain_render_timing_cache_miss(unsigned reason, unsigned changed_word);
void terrain_render_timing_pass(unsigned indices, unsigned mode);
void terrain_render_timing_draw(unsigned indices);
void terrain_render_timing_report(unsigned frames);
void terrain_render_timing_sort(unsigned count, bool ordered);

#endif
