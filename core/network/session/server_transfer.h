#ifndef NUMC3DS_SERVER_TRANSFER_H
#define NUMC3DS_SERVER_TRANSFER_H

int server_transfer_install();
/* leaves the old world on the next frame after a server disconnect; DisconnectionScreen only does it from its
   first tick, which doesn't run when the start menu replaces it right away */
void server_transfer_request_leave();

#endif
