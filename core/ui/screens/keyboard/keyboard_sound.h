#ifndef NUMC3DS_KEYBOARD_SOUND_H
#define NUMC3DS_KEYBOARD_SOUND_H
#include "rt.h"
u32 keyboard_sound_event(u32 sound);
void keyboard_sound_play_key(void *screen);
void keyboard_sound_play_focus(void *screen);
#endif
