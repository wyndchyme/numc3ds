#ifndef NUMC3DS_WORLD_SAVE_DECISIONS_H
#define NUMC3DS_WORLD_SAVE_DECISIONS_H

/* records each point where NuMC3DS can withhold a chunk or metadata write */
enum { SAVE_BLOCK_NO_STORAGE, SAVE_BLOCK_CORRUPT, SAVE_BLOCK_COUNT };

void save_decision_metadata_read(const char *directory, int read_result, unsigned version, int valid);
void save_decision_metadata_commit(const char *directory, unsigned previous, int write_ok, unsigned operation_state);
void save_decision_mark_corrupt(const char *reason, int has_position, int x, int z, unsigned dimension);
void save_decision_record(int blocked_reason);
void save_decision_record_result(int written);
void save_decision_unsaved();
/* Logs counters since the previous summary together with the level's storage state */
void save_decision_summary(const char *phase, void *level);

#endif
