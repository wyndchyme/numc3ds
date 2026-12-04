#ifndef NUMC3DS_SERVER_CHUNK_SENDER_H
#define NUMC3DS_SERVER_CHUNK_SENDER_H

int server_chunk_sender_install();
/* queued is {dimension, chunk x, chunk z}, as in the ServerPlayer chunk queue */
int server_chunk_sender_send(void *player, const int queued[3]);

#endif
