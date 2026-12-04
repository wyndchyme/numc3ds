#ifndef NUMC3DS_DETAILED_PLAYER_LIST_SERVICE_H
#define NUMC3DS_DETAILED_PLAYER_LIST_SERVICE_H

struct DetailedPlayerList {
    char *players;
    char *details;
    int count;
};

int command_collect_detailed_player_list(void *level, void *server_handler, const char *mode,
                                         DetailedPlayerList *result);
void command_destroy_detailed_player_list(DetailedPlayerList *result);

#endif
