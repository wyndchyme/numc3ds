#ifndef NUMC3DS_GRAPHICS_ALLOCATION_ACCOUNTING_H
#define NUMC3DS_GRAPHICS_ALLOCATION_ACCOUNTING_H

int graphics_allocation_accounting_install();
/* Logs the complete live-allocation breakdown now, tagged with reason */
void graphics_allocation_accounting_report(const char *reason);

#endif
