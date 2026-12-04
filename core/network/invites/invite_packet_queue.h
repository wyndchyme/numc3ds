#include <atomic>
#ifndef NUMC3DS_INVITE_PACKET_QUEUE_H
#define NUMC3DS_INVITE_PACKET_QUEUE_H

#include "peer_packet.h"
#include "invite_types.h"

enum { INVITE_QUEUE_PACKETS = 64, INVITE_QUEUE_SLOTS = INVITE_MAX_PEERS, INVITE_QUEUE_NONE = INVITE_QUEUE_PACKETS };

struct InviteQueuedPacket {
    u8 slot;
    u16 length;
    u32 token;
    u8 bytes[PEER_PACKET_PAYLOAD_LIMIT];
};

struct InvitePacketQueue {
    std::atomic<u32> locked;
    u8 enabled;
    u16 free_head;
    u16 head[INVITE_QUEUE_SLOTS];
    u16 tail[INVITE_QUEUE_SLOTS];
    u16 next[INVITE_QUEUE_PACKETS];
    u8 cursor;
    InviteQueuedPacket packets[INVITE_QUEUE_PACKETS];
};

/* busy or full returns 0; retry without discarding the packet
   stop the producer's session before reset, slot zero pops any peer */
[[nodiscard]] int invite_packet_queue_reset(InvitePacketQueue *queue);
[[nodiscard]] int invite_packet_queue_enable(InvitePacketQueue *queue);
[[nodiscard]] int invite_packet_queue_push(InvitePacketQueue *queue, u8 slot, u32 token, const void *bytes, u32 length);
[[nodiscard]] int invite_packet_queue_pop(InvitePacketQueue *queue, u8 slot, InviteQueuedPacket *packet);

#endif
