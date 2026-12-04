#ifndef NUMC3DS_WEATHER_SERVICE_H
#define NUMC3DS_WEATHER_SERVICE_H

#include <3ds/types.h>

void *weather_of(void *level);
void weather_apply(void *level, int raining, int thunder, int durationTicks);
void weather_sync_remote(void *level, float rain, float lightning);

#endif
