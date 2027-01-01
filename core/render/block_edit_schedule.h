#ifndef NUMC3DS_BLOCK_EDIT_SCHEDULE_H
#define NUMC3DS_BLOCK_EDIT_SCHEDULE_H

int block_edit_schedule_install();
/* call before a dimension frees its chunks */
void block_edit_schedule_release_dimension(const void *dimension);
/* call before a player's chunk source is destroyed. unfinished meshes return their chunks through it, and it only
   passes them on to its parent, so they go there directly from now on */
void block_edit_schedule_release_player_source(const void *source);

#endif
