#ifndef NUMC3DS_KEYBOARD_DICTIONARY_DATA_H
#define NUMC3DS_KEYBOARD_DICTIONARY_DATA_H

#include <atomic>
#include "rt.h"

int keyboard_dictionary_data_name(unsigned language, char name[64]);
/* worker call, the returned allocation transfers to the caller, a changed request cancels loading */
void *keyboard_dictionary_data_load(unsigned language, u32 request, const std::atomic<u32> *requested, unsigned *bytes);

#endif
