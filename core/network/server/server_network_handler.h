#ifndef NUMC3DS_SERVER_NETWORK_HANDLER_H
#define NUMC3DS_SERVER_NETWORK_HANDLER_H

enum { SERVER_PLAYER_LIMIT_FAILED = -2 };

void *server_network_handler_for_game(void *game);
void *server_network_handler_resolve_player(void *game, void *entity);
int server_network_handler_max_players(void *handler);
int server_network_handler_set_max_players(void *handler, int requested, int *applied);
int server_network_handler_on_transfer_request(void *handler, const void *identifier, const char *address, int port);

#endif
