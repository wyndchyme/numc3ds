#ifndef NUMC3DS_COMMAND_PLAYER_LIST_SERVICE_H
#define NUMC3DS_COMMAND_PLAYER_LIST_SERVICE_H

using CommandPlayerNameVisitor = void (*)(const char *name, void *context);
void command_visit_player_names(void *level, CommandPlayerNameVisitor visitor, void *context);

int command_collect_player_names(void *level, char *out, unsigned capacity, int *count);

#endif
