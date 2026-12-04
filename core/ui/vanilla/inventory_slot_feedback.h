#ifndef NUMC3DS_INVENTORY_SLOT_FEEDBACK_H
#define NUMC3DS_INVENTORY_SLOT_FEEDBACK_H

using InventoryScreenRenderFn = void(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, void *, unsigned, float);

void inventory_slot_feedback_render(InventoryScreenRenderFn render, void *screen, void *x, void *y, unsigned mask,
                                    float partial_tick);
int inventory_slot_feedback_install();

#endif
