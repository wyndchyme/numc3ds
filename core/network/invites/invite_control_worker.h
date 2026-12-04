#ifndef NUMC3DS_INVITE_CONTROL_WORKER_H
#define NUMC3DS_INVITE_CONTROL_WORKER_H

#include "invite_coordinator.h"

/* Submit and poll one job at a time from the main thread
   the worker sleeps when idle; its event and stack last until process exit */
int invite_control_worker_submit(const InviteControlRequest *request);
/* 0: pending; 1: success; negative: failure, completion copies reply and frees the job slot */
int invite_control_worker_poll(InviteControlReply *reply);
void invite_control_worker_cancel();

#endif
