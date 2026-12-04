#ifndef NUMC3DS_CLIENT_UPDATE_COST_H
#define NUMC3DS_CLIENT_UPDATE_COST_H

/* reports one "NuMC3DS client-cost" line per second while SD logging is enabled: client update time split into
   incoming packets, Level::tick and the HUD tick */
int client_update_cost_install();

#endif
