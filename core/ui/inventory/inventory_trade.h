#ifndef NUMC3DS_INVENTORY_TRADE_H
#define NUMC3DS_INVENTORY_TRADE_H

#include "inventory_stack.h"

void inventory_trade_read_result(const void *screen, InventoryStack *result);
bool inventory_trade_can_complete(const void *screen);

#endif
