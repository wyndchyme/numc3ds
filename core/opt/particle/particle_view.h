#ifndef NUMC3DS_PARTICLE_VIEW_H
#define NUMC3DS_PARTICLE_VIEW_H

#include "rt.h"

struct PickupAnimations {
    void **begin;
    void **end;
    void **capacity;
};

struct ParticleView {
    u8 reserved00[0x84];
    void *region;
    u8 reserved88[0xC];
    float position[3];
    float previous_position[3];
    u8 stopped;
    u8 reservedad[0x3];
    float bounds[6];
};

static_assert(offsetof(ParticleView, region) == 0x84, "ParticleView.region");
static_assert(offsetof(ParticleView, position) == 0x94, "ParticleView.position");
static_assert(offsetof(ParticleView, previous_position) == 0xA0, "ParticleView.previous_position");
static_assert(offsetof(ParticleView, stopped) == 0xAC, "ParticleView.stopped");
static_assert(offsetof(ParticleView, bounds) == 0xB0, "ParticleView.bounds");

struct ParticleEngineView {
    u8 reserved00[0x290];
    PickupAnimations pickup_animations;
};

static_assert(offsetof(ParticleEngineView, pickup_animations) == 0x290, "ParticleEngineView.pickup_animations");

#endif
