#ifndef NUMC3DS_MAKE_INFINITE_PROGRESS_H
#define NUMC3DS_MAKE_INFINITE_PROGRESS_H

int make_infinite_progress_open(void *game, const char *world_id);
int make_infinite_progress_matches(const void *handler);
float make_infinite_progress_percent(const void *handler);

#endif
