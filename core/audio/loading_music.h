#ifndef NUMC3DS_LOADING_MUSIC_H
#define NUMC3DS_LOADING_MUSIC_H

int loading_music_install_hook();
void loading_music_begin(void *screen, void *game);
void loading_music_finish(void *screen, int entered_world);

#endif
