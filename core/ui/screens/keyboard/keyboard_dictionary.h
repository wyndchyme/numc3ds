#ifndef NUMC3DS_KEYBOARD_DICTIONARY_H
#define NUMC3DS_KEYBOARD_DICTIONARY_H

int keyboard_dictionary_prepare(void *engine, unsigned language);
int keyboard_dictionary_installed(unsigned keyboard_language);
void keyboard_dictionary_scan();
void keyboard_dictionary_close(void *engine);
void keyboard_dictionary_poll(void *engine);

#endif
