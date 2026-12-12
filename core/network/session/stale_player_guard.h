#ifndef NUMC3DS_STALE_PLAYER_GUARD_H
#define NUMC3DS_STALE_PLAYER_GUARD_H

/* clears ClientInstance::player when it points at a freed local player */
int stale_player_guard_install();

#endif
