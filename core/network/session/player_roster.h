#ifndef NUMC3DS_PLAYER_ROSTER_H
#define NUMC3DS_PLAYER_ROSTER_H

#include "rt.h"

struct PlayerRosterEntry {
    u8 uuid[16];
    char name[128];
    char texture[256];
    int resource_type;
};

struct PlayerRoster {
    PlayerRosterEntry *entries;
    u32 count;
};

/* returns 1 for a changed roster, 0 for unchanged, and -1 on allocation failure */
int player_roster_refresh(PlayerRoster *roster, void *game, void *client);
void player_roster_release(PlayerRoster *roster);

#endif
