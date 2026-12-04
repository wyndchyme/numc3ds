#ifndef NUMC3DS_SERVER_FORM_SCREEN_H
#define NUMC3DS_SERVER_FORM_SCREEN_H

#include "network/discovery/server_repository.h"

enum ServerFormResult { SERVER_FORM_PLAY = 1, SERVER_FORM_SAVE = 2, SERVER_FORM_DELETE = 3 };
using ServerFormComplete = void (*)(void *context, const ServerEntry *entry, int result);

int server_form_screen_open(void *owner, const ServerEntry *entry, ServerFormComplete complete, void *context);
void server_form_screen_reset();

#endif
