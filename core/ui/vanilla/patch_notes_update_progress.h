#ifndef NUMC3DS_PATCH_NOTES_UPDATE_PROGRESS_H
#define NUMC3DS_PATCH_NOTES_UPDATE_PROGRESS_H

#include <3ds/types.h>

bool patch_notes_update_progress_open(void *game, bool installing);
bool patch_notes_update_progress_matches(const void *handler);
bool patch_notes_update_progress_has_bar(const void *handler);
/* the current install step ("Checking installed files..." and so on) while installing; false otherwise */
bool patch_notes_update_progress_message(const void *handler, u32 *out);

#endif
