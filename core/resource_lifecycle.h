#ifndef NUMC3DS_RESOURCE_LIFECYCLE_H
#define NUMC3DS_RESOURCE_LIFECYCLE_H

#include "rt.h"

int resource_lifecycle_install_hook();

unsigned resource_lifecycle_ready();
unsigned resource_lifecycle_epoch();

#endif
