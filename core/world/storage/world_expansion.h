#ifndef NUMC3DS_WORLD_EXPANSION_H
#define NUMC3DS_WORLD_EXPANSION_H

int world_expansion_available(int generator, unsigned world_size);
int world_expansion_can_expand_saved_world(const char *path);
/* called on the main thread after a verified extdata backup has completed */
int world_expansion_commit(const char *path, const char *backup_path, const char *backup_suffix);

#endif
