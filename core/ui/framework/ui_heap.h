#ifndef NUMC3DS_UI_HEAP_H
#define NUMC3DS_UI_HEAP_H

#include "state.h"

static inline void *ui_heap_alloc(unsigned size) {
    return s->host.heap_alloc(size);
}

static inline void ui_heap_free(void *allocation) {
    s->host.heap_free(allocation);
}

#endif
