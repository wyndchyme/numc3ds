#ifndef NUMC3DS_AUXILIARY_WORKERS_H
#define NUMC3DS_AUXILIARY_WORKERS_H

/* new 3DS gets 2 extra workers next to the streaming one: ready meshes preempt chunk work on core 2, overworld
   gen runs on core 1 within the time limit. pool visits both for completion + shutdown. jobs get there by explicit
   routing outside the native worker groups */

int auxiliary_workers_install();
/* creates and starts the workers once, on the main thread, new 3DS only */
void auxiliary_workers_ensure();
unsigned auxiliary_worker_count();
void *auxiliary_worker_at(unsigned index);
/* returns the core-2 priority mesh worker, or native_choice when it is absent */
void *auxiliary_worker_choose_mesh(void *native_choice);
/* jobs the generation worker can hold beside the native streaming workers: zero or one */
unsigned auxiliary_worker_generation_capacity();
/* reserves at most one generation job on core 1 until that worker completes a job, otherwise returns
   native_choice, call on main immediately before queueing the selected job */
void *auxiliary_worker_choose_generation(void *native_choice);

#endif
