#ifndef NUMC3DS_INVENTORY_MUTATION_SERVICE_H
#define NUMC3DS_INVENTORY_MUTATION_SERVICE_H

int command_inventory_clear_players(void **players, unsigned count, void *item, int data, int max_count,
                                    int *removed_total);

#endif
