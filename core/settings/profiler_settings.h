#ifndef NUMC3DS_PROFILER_SETTINGS_H
#define NUMC3DS_PROFILER_SETTINGS_H

enum ProfilerSetting {
    PROFILER_OVERLAY,
    PROFILER_CORNER,
    PROFILER_SCALE,
    PROFILER_OPACITY,
    PROFILER_FRAME_GRAPH,
    PROFILER_SETTING_COUNT
};

enum { PROFILER_OVERLAY_OFF, PROFILER_OVERLAY_FPS, PROFILER_OVERLAY_FULL };

int profiler_settings_get(ProfilerSetting setting);
void profiler_settings_set(ProfilerSetting setting, int value);
int profiler_settings_minimum(ProfilerSetting setting);
int profiler_settings_maximum(ProfilerSetting setting);
int profiler_settings_step(ProfilerSetting setting);
void profiler_settings_read_preference(const char *name, const char *value);
void profiler_settings_append_preferences(void *properties);

#endif
