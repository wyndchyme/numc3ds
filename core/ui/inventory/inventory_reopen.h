#ifndef NUMC3DS_INVENTORY_REOPEN_H
#define NUMC3DS_INVENTORY_REOPEN_H

#include <3ds/types.h>

/* A ContainerOpen for the container that is already open (same window id and type, its screen on top) keeps the
   screen instead of stacking a second one, and discards the carried stack. Servers use this to reset a menu after
   rejecting a click, then resend the slots with ContainerSetContent. */
int inventory_reopen_install();

/* the inventory, crafting and creative screens: the player's own inventory (window 0) */
bool inventory_is_player_inventory_screen(u32 vtable);

#endif
