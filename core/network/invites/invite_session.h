#ifndef NUMC3DS_INVITE_SESSION_H
#define NUMC3DS_INVITE_SESSION_H

#include "invite_code.h"
#include "../platform/datagram_backend.h"

enum InviteSessionState {
    INVITE_IDLE,
    INVITE_PREPARING,
    INVITE_CONNECTING,
    INVITE_READY,
    INVITE_STOPPING,
    INVITE_FAILED
};
enum InviteSessionError {
    INVITE_ERROR_NONE,
    INVITE_ERROR_NETWORK,
    INVITE_ERROR_SERVICE,
    INVITE_ERROR_EXPIRED,
    INVITE_ERROR_FULL,
    INVITE_ERROR_TIMEOUT,
    INVITE_ERROR_PLATFORM,
    INVITE_ERROR_COORDINATOR_TIMEOUT,
    INVITE_ERROR_RELAY_CREDENTIALS,
    INVITE_ERROR_RELAY_TIMEOUT,
    INVITE_ERROR_RELAY_REJECTED,
    INVITE_ERROR_PUBLISH,
    INVITE_ERROR_GAME_CONNECTION
};

int invite_session_install();
int invite_session_host();
int invite_session_join(const char *code);
int invite_session_game_connection_failed();
void invite_session_stop();
InviteSessionState invite_session_state();
InviteSessionError invite_session_error();
const char *invite_session_code();
int invite_session_endpoint(const char *code, DatagramEndpoint *endpoint);

#endif
