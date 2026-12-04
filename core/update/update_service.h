#ifndef NUMC3DS_UPDATE_SERVICE_H
#define NUMC3DS_UPDATE_SERVICE_H
#include <3ds/types.h>

enum class UpdateState : u32 { Idle, Checking, Available, Installing, Current, Error, Recovery, Restart };

bool update_check();
bool update_accept();
void update_dismiss();
UpdateState update_state();
u32 update_progress();
const char *update_notes();
const char *update_error();

#endif
