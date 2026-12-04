#ifndef NUMC3DS_PATCH_NOTES_UPDATE_PROGRESS_H
#define NUMC3DS_PATCH_NOTES_UPDATE_PROGRESS_H

bool patch_notes_update_progress_open(void *game, bool installing);
bool patch_notes_update_progress_matches(const void *handler);
bool patch_notes_update_progress_has_bar(const void *handler);

#endif
