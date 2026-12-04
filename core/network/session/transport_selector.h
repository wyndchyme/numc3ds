#ifndef NUMC3DS_TRANSPORT_SELECTOR_H
#define NUMC3DS_TRANSPORT_SELECTOR_H

#include "../../rt.h"

enum TransportKind { TRANSPORT_OFFLINE = 0, TRANSPORT_IP = 1 };

int transport_selector_install();
int transport_selector_kind();
const char *transport_selector_server_address();
u16 transport_selector_server_port();
int transport_selector_select_connection(const void *connection);
int transport_selector_select_external(const void *connection);
void transport_selector_prepare_browser();
void transport_selector_set_browser_active(int active);

#endif
