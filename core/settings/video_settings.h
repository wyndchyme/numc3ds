#ifndef NUMC3DS_VIDEO_SETTINGS_H
#define NUMC3DS_VIDEO_SETTINGS_H

enum VideoSetting {
    VIDEO_ADVANCED,
    VIDEO_CLOUDS,
    VIDEO_SMOOTH_LIGHTING,
    VIDEO_MIPMAP_LEVELS,
    VIDEO_PARTICLE_DISTANCE,
    VIDEO_WEATHER,
    VIDEO_PARTICLES,
    VIDEO_ENTITY_DISTANCE,
    VIDEO_HUD_LOCATION,
    VIDEO_CHAT_SIZE,
    VIDEO_GUI_LAYOUT,
    VIDEO_SETTING_COUNT
};

enum { VIDEO_OFF, VIDEO_FAST, VIDEO_FANCY };
enum { VIDEO_MAX_MIPMAP_LEVEL = 2 };
enum { VIDEO_HUD_TOP, VIDEO_HUD_BOTTOM };
enum { VIDEO_CHAT_SMALL, VIDEO_CHAT_MEDIUM, VIDEO_CHAT_DEFAULT };
/* NuMC3DS: chests on the top screen with the inventory below; Classic: the native one-screen chest */
enum { VIDEO_GUI_NUMC3DS, VIDEO_GUI_CLASSIC };
/* Particles use VIDEO_FAST for Reduced, the top entity distance draws at any range */
enum { VIDEO_ENTITY_DISTANCE_UNLIMITED = 128 };

int video_settings_get(VideoSetting setting);
void video_settings_set(VideoSetting setting, int value);
void video_settings_read_preference(const char *name, const char *value);
void video_settings_append_preferences(void *properties);
/* Lowers entity defaults on Old 3DS, saved preferences still override them */
void video_settings_apply_console_defaults();

#endif
