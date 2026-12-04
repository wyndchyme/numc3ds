#ifndef NUMC3DS_WORLD_TRANSFER_SERVICE_H
#define NUMC3DS_WORLD_TRANSFER_SERVICE_H

#include "world_transfer_journal.h"

enum { WORLD_TRANSFER_EXPORT_ID = 0x3F4, WORLD_TRANSFER_CANCEL_ID = 0x3F5 };

int world_transfer_install_hook();
void world_transfer_remove_hooks();
void world_transfer_edit_setup(void *screen);
void world_transfer_edit_closed(void *screen);
int world_transfer_edit_pressed(void *screen, void *event);
void world_transfer_request_export(void *screen);
void world_transfer_tick(void *screen);
int world_transfer_on_progress_destroy(void *screen);
void world_transfer_reopen_after_progress();
void world_transfer_cancel();
int world_transfer_is_active();
const char *world_transfer_progress_message();
float world_transfer_progress_percent();
void world_transfer_summary_invalidate();

const char *world_transfer_cleanup_path();

#endif
