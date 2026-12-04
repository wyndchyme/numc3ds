#ifndef NUMC3DS_RENDER_DISTANCE_H
#define NUMC3DS_RENDER_DISTANCE_H
#include "../rt.h"
int render_distance_minimum();
int render_distance_default();
int render_distance_maximum();
int render_distance_get(void *options);
void render_distance_set(void *options, int chunks);
int render_distance_warning_acknowledged();
void render_distance_acknowledge_warning(void *options);
void render_distance_read_preference(const char *name, const char *value);
void render_distance_append_preferences(void *properties);
int render_distance_install();
#endif
