#ifndef NUMC3DS_INVITES_TRACE_H
#define NUMC3DS_INVITES_TRACE_H
#include "../network_debug.h"
#include "../../core/network/platform/datagram_backend.h"
void diagnostic_invite_control(int operation, int finished, int success, unsigned status, int https, int platform,
                               int tls, int https_operation, bool relay_dns_failed);
void diagnostic_invite_state(int state, unsigned ready, unsigned relayed, unsigned error);
void diagnostic_invite_failure(int host, int state, int error, unsigned candidates, unsigned peers, int published);
void diagnostic_invite_data_failure(int stage, int datagram, int stun_error, s32 socket_error, u32 socket_operation);
void diagnostic_invite_receive_overflow(unsigned slot, u32 now_ms);
/* Invite data worker thread only, Logs when any reported TURN field changes */
void diagnostic_invite_turn(int state, unsigned attempts, unsigned challenges, unsigned responses, int error_code,
                            int send_error, const DatagramEndpoint *server);
#endif
