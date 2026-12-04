#ifndef NUMC3DS_CONNECTION_PROGRESS_H
#define NUMC3DS_CONNECTION_PROGRESS_H
#include "../invites/invite_session.h"

int connection_progress_install();
void connection_progress_reset();
void connection_progress_begin();
void connection_progress_fail();
void connection_progress_abort(InviteSessionError invite_error);

#endif
