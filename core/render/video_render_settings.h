#ifndef NUMC3DS_VIDEO_RENDER_SETTINGS_H
#define NUMC3DS_VIDEO_RENDER_SETTINGS_H

#include "../settings/video_settings.h"

int video_render_settings_install();
void video_render_settings_changed(VideoSetting setting);
void video_render_settings_resources_ready(void *game);

#endif
