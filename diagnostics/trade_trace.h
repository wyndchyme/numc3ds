#ifndef NUMC3DS_TRADE_TRACE_H
#define NUMC3DS_TRADE_TRACE_H

#include "../core/rt.h"

int trade_trace_install();
void diagnostic_trade_sent(u32 packet_id, const void *packet);
void diagnostic_trade_interaction_query(void *entity, void *player, int available);
void diagnostic_trade_interaction_begin(void *entity, void *player);
void diagnostic_trade_interaction_end(int result);

#endif
