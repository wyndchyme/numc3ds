#ifndef NUMC3DS_WORLD_BACKUP_H
#define NUMC3DS_WORLD_BACKUP_H

struct WorldBackup;

/* the task copies and verifies the complete extdata directory without changing
   the source, poll for success before using world_backup_path */
WorldBackup *world_backup_begin(const char *world_id);
int world_backup_poll(WorldBackup *backup);
const char *world_backup_path(const WorldBackup *backup);
void world_backup_close(WorldBackup *backup);

#endif
