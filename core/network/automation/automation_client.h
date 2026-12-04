#ifndef NUMC3DS_AUTOMATION_CLIENT_H
#define NUMC3DS_AUTOMATION_CLIENT_H

#include "automation_transport.h"
#include "session_cipher.h"

namespace automation {

ConnectResult connect(void *client, std::string_view uri);
TransportState connection_state(void *client);
void disconnect_client(void *client);
KeyExchangeResult enable_encryption(void *origin, std::string_view peer_key, std::string_view salt,
                                    std::span<char> public_key);
int install_client();

}

#endif
