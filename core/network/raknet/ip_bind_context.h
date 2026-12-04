#ifndef NUMC3DS_IP_BIND_CONTEXT_H
#define NUMC3DS_IP_BIND_CONTEXT_H

#include "../../rt.h"

int ip_bind_context_install();
int ip_bind_context_port(const void *socket, u16 *port);

#endif
