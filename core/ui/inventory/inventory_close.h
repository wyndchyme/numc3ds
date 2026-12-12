#ifndef NUMC3DS_INVENTORY_CLOSE_H
#define NUMC3DS_INVENTORY_CLOSE_H

#include "ui_types.h"

/* sends ContainerClose for window 0 when the player closes the inventory, crafting or creative screen (the game
   only sends it for containers). nothing for server-requested closes or whole-stack swaps */
int inventory_close_install();

/* called by ScreenStack::processPendingRequests before it pops the top `pops` screens */
void inventory_close_before_pops(const void *stack, const UiShared *begin, const UiShared *end, int pops,
                                 bool pushes_pending);

#endif
