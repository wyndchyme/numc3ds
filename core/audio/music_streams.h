#ifndef NUMC3DS_MUSIC_STREAMS_H
#define NUMC3DS_MUSIC_STREAMS_H

int music_streams_install();
void music_streams_update(void *backend);
void music_streams_crossfade(void *backend, void *channel, unsigned name_hash);

#endif
