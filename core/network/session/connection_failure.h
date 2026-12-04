#ifndef NUMC3DS_CONNECTION_FAILURE_H
#define NUMC3DS_CONNECTION_FAILURE_H

int connection_failure_install();
#include "../invites/invite_session.h"

void connection_failure_show_for_game(void *game, InviteSessionError invite_error);
InviteSessionError connection_failure_invite_override();

#endif
