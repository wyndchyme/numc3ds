#ifndef NUMC3DS_SELECTOR_SERVICE_H
#define NUMC3DS_SELECTOR_SERVICE_H

#include <3ds/types.h>
#include "../rt.h"

enum { SELECTOR_TARGET_CAPACITY = 128 };

float entity_pos(void *e, int axis);
void entity_name(void *e, char *out, unsigned cap);

#endif
