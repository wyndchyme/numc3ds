#ifndef NUMC3DS_INVITE_CONNECTION_H
#define NUMC3DS_INVITE_CONNECTION_H

using InviteConnectionContinueFn = int (*)(void *, short *, void *);

int invite_connection_install();
int invite_connection_begin(const char *code, void *handler, const void *remote, const void *local,
                            InviteConnectionContinueFn resume);
void invite_connection_cancel();

#endif
