#ifndef NUMC3DS_GLOBAL_RESOURCES_RECOVERY_H
#define NUMC3DS_GLOBAL_RESOURCES_RECOVERY_H
int global_resources_recovery_install();
int global_resources_recovery_pending();
int global_resources_recovery_begin();
void global_resources_recovery_ready();
void global_resources_recovery_reset();
void global_resources_recovery_enable(int enabled);
#endif
