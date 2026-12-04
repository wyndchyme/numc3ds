#include "runtime/atomic_transition.h"
#include <atomic>
#include "invite_packet_queue.h"

static int acquire(InvitePacketQueue *queue) {
    return numc3ds::try_transition(queue->locked, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire);
}

static void release(InvitePacketQueue *queue) {
    std::atomic_store_explicit(&queue->locked, 0, std::memory_order_release);
}

int invite_packet_queue_reset(InvitePacketQueue *queue) {
    if (!queue || !acquire(queue)) {
        return 0;
    }
    for (u32 index = 0; index < INVITE_QUEUE_PACKETS; index++) {
        queue->next[index] = static_cast<u16>(index + 1);
    }
    for (u32 index = 0; index < INVITE_QUEUE_SLOTS; index++) {
        queue->head[index] = INVITE_QUEUE_NONE;
        queue->tail[index] = INVITE_QUEUE_NONE;
    }
    queue->free_head = 0;
    queue->cursor = 0;
    queue->enabled = 0;
    release(queue);
    return 1;
}

int invite_packet_queue_enable(InvitePacketQueue *queue) {
    if (!queue || !acquire(queue)) {
        return 0;
    }
    queue->enabled = 1;
    release(queue);
    return 1;
}

int invite_packet_queue_push(InvitePacketQueue *queue, u8 slot, u32 token, const void *bytes, u32 length) {
    if (!queue || !slot || slot > INVITE_QUEUE_SLOTS || !bytes || !length || length > PEER_PACKET_PAYLOAD_LIMIT ||
        !acquire(queue)) {
        return 0;
    }
    u16 index = queue->free_head;
    if (!queue->enabled || index == INVITE_QUEUE_NONE) {
        release(queue);
        return 0;
    }
    queue->free_head = queue->next[index];
    InviteQueuedPacket *packet = &queue->packets[index];
    packet->slot = slot;
    packet->length = static_cast<u16>(length);
    packet->token = token;
    cp(packet->bytes, bytes, length);
    queue->next[index] = INVITE_QUEUE_NONE;
    if (queue->tail[slot - 1] == INVITE_QUEUE_NONE) {
        queue->head[slot - 1] = index;
    } else {
        queue->next[queue->tail[slot - 1]] = index;
    }
    queue->tail[slot - 1] = index;
    release(queue);
    return 1;
}

int invite_packet_queue_pop(InvitePacketQueue *queue, u8 slot, InviteQueuedPacket *packet) {
    if (!queue || slot > INVITE_QUEUE_SLOTS || !packet || !acquire(queue)) {
        return 0;
    }
    u32 selected = slot ? slot - 1 : queue->cursor;
    if (!slot) {
        for (u32 checked = 0; checked < INVITE_QUEUE_SLOTS && queue->head[selected] == INVITE_QUEUE_NONE; checked++) {
            selected = (selected + 1) % INVITE_QUEUE_SLOTS;
        }
    }
    u16 index = queue->head[selected];
    if (!queue->enabled || index == INVITE_QUEUE_NONE) {
        release(queue);
        return 0;
    }
    InviteQueuedPacket *input = &queue->packets[index];
    packet->slot = input->slot;
    packet->length = input->length;
    packet->token = input->token;
    cp(packet->bytes, input->bytes, input->length);
    queue->head[selected] = queue->next[index];
    if (queue->head[selected] == INVITE_QUEUE_NONE) {
        queue->tail[selected] = INVITE_QUEUE_NONE;
    }
    queue->next[index] = queue->free_head;
    queue->free_head = index;
    queue->cursor = static_cast<u8>((selected + 1) % INVITE_QUEUE_SLOTS);
    release(queue);
    return 1;
}
