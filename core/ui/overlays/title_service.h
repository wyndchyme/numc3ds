#ifndef NUMC3DS_TITLE_SERVICE_H
#define NUMC3DS_TITLE_SERVICE_H

enum TitleAction {
    TITLE_ACTION_CLEAR,
    TITLE_ACTION_RESET,
    TITLE_ACTION_TITLE,
    TITLE_ACTION_SUBTITLE,
    TITLE_ACTION_ACTIONBAR,
    TITLE_ACTION_TIMES
};

void title_service_handle_packet(int action, const char *text, int fade_in, int stay, int fade_out);
int title_service_install_hooks();
void title_service_render(void *screen);
void title_service_reset();

#endif
