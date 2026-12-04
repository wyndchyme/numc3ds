#ifndef NUMC3DS_SERVER_NETWORK_STATUS_H
#define NUMC3DS_SERVER_NETWORK_STATUS_H

#include "network/invites/invite_session.h"

void invite_error_label(char *text, unsigned capacity, InviteSessionError error);
void server_network_status_draw(void *screen);
void server_network_status_reset();
#endif
