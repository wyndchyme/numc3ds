#ifndef NUMC3DS_FRAME_TIMING_H
#define NUMC3DS_FRAME_TIMING_H

enum {
    FRAME_TIMING_UPDATE,
    FRAME_TIMING_WORLD,
    FRAME_TIMING_CLIENT,
    FRAME_TIMING_SIMULATION,
    FRAME_TIMING_CHUNKS,
    FRAME_TIMING_BLOCK_SOURCE,
    FRAME_TIMING_NETWORK_FLUSH,
    FRAME_TIMING_APP_TICK,
    FRAME_TIMING_MAP,
    FRAME_TIMING_PHASES
};

struct FrameTimingSample {
    unsigned milliseconds;
    unsigned maximum;
    unsigned calls;
};

using ChunkTickFunction = void (*)(void *, void *, const unsigned long long *);
using MapSampleFunction = void (*)(void *, void *, void *, void *);
ChunkTickFunction frame_timing_chunk_tick_function();

int frame_timing_install();
int frame_timing_player_simulation(void *player, const unsigned long long *tick,
                                   int (*run)(void *, const unsigned long long *));
void frame_timing_sample(FrameTimingSample samples[FRAME_TIMING_PHASES]);
void frame_timing_player_sections(void *player, unsigned started, unsigned chunks_finished, unsigned finished);
void frame_timing_map_sample(void *item, void *level, void *entity, void *data, MapSampleFunction run);

#endif
