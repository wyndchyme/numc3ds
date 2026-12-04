#ifndef NUMC3DS_PROGRESS_PANORAMA_H
#define NUMC3DS_PROGRESS_PANORAMA_H

void progress_panorama_begin(void *screen);
void progress_panorama_end(void *screen);
void progress_panorama_invalidate();
bool progress_panorama_active();
bool progress_panorama_ready(void *screen);
bool progress_panorama_is_top(const void *context);

#endif
