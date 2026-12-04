#ifndef NUMC3DS_SERVER_PACK_SESSION_H
#define NUMC3DS_SERVER_PACK_SESSION_H

void server_pack_session_offer(void *handler, const void *packet, int invalid_keys);
/* returns zero when the stock handler should process an empty stack */
int server_pack_session_stack(void *handler, const void *packet);
void server_pack_session_data_info(void *handler, const void *packet);
void server_pack_session_chunk(void *handler, const void *packet);
/* a nonzero result transfers this tick to a new screen, return from the current render pass */
int server_pack_session_tick(void *owner_screen);
void server_pack_session_reset();
int server_pack_session_failure_pending();
void server_pack_session_clear_failure();
const char *server_pack_session_loading_key();
float server_pack_session_loading_percent();

#endif
