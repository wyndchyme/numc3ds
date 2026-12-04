#ifndef NUMC3DS_INCOMING_PACKET_BUDGET_H
#define NUMC3DS_INCOMING_PACKET_BUDGET_H

int incoming_packet_budget_install();

struct IncomingPacketBudgetStats {
    unsigned long packets, cutoffs;
};
/* packets received and drains stopped by the budget with packets still queued, since the last call */
IncomingPacketBudgetStats incoming_packet_budget_take_stats();

#endif
