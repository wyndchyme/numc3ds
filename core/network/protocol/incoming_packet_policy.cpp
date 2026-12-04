#include "incoming_packet_policy.h"
#include "protocol.h"

enum { PACKET_ID_LIMIT_BEFORE_AUTHENTICATION = 6 };

int incoming_packet_allowed(u32 packet_id, int authenticated) {
    return authenticated || static_cast<s32>(packet_id) < PACKET_ID_LIMIT_BEFORE_AUTHENTICATION;
}
