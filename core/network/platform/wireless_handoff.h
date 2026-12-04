#ifndef NUMC3DS_WIRELESS_HANDOFF_H
#define NUMC3DS_WIRELESS_HANDOFF_H

int wireless_handoff_install();
void wireless_handoff_begin(void *screen);
int wireless_handoff_ready(void *screen);
void wireless_handoff_end(void *screen);

#endif
