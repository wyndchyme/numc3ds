#ifndef NUMC3DS_VIDEO_SETTINGS_H
#define NUMC3DS_VIDEO_SETTINGS_H

enum VideoSetting {
    VIDEO_CLOUDS,
    VIDEO_FAST_STRUCTURE_SEARCH,
    VIDEO_SMOOTH_LIGHTING,
    VIDEO_PNG_SKINS,
    VIDEO_MIPMAP_LEVELS,
    VIDEO_FAST_MOB_SETUP,
    VIDEO_PARTICLE_DISTANCE,
    VIDEO_WEATHER,
    VIDEO_FAST_MAP_SAVING,
    VIDEO_PARTICLES,
    VIDEO_DYNAMIC_LIGHTS,
    VIDEO_ENTITY_DISTANCE,
    VIDEO_SKIP_LEAVE_WRITES,
    VIDEO_CHAT_SIZE,
    VIDEO_3D_DROPPED_ITEMS,
    VIDEO_KEEP_LOOT_TABLES,
    VIDEO_GUI_LAYOUT,
    VIDEO_FAST_CHUNK_DRAWING,
    VIDEO_LEAF_FACE_CULLING,
    VIDEO_FAST_WORLD_EXIT,
    VIDEO_MEMORY_GUARD,
    VIDEO_AUTOSAVE,
    VIDEO_MAX_FRAMERATE,
    VIDEO_SOLID_FAR_LEAVES,
    VIDEO_SETTING_COUNT
};

enum { VIDEO_OFF, VIDEO_FAST, VIDEO_FANCY };
enum { VIDEO_MAX_MIPMAP_LEVEL = 2 };
enum { VIDEO_CHAT_SMALL, VIDEO_CHAT_REGULAR };
/* the screen shows 60 images a second, only whole parts of that look even */
enum { VIDEO_FRAMERATE_20, VIDEO_FRAMERATE_30, VIDEO_FRAMERATE_60 };
/* NuMC3DS: chests on the top screen with the inventory below, and chat on the bottom screen while playing;
   Classic: the native one-screen chest and the map */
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
