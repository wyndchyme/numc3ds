#ifndef NUMC3DS_UPDATE_SERVICE_H
#define NUMC3DS_UPDATE_SERVICE_H
#include <3ds/types.h>

enum class UpdateState : u32 { Idle, Checking, Available, Installing, Current, Error, Recovery, Restart };
/* what Installing is doing: hashing the installed files, downloading the changed ones, replacing them */
enum class UpdateInstallStep : u32 { Verifying, Downloading, Applying };

bool update_check();
bool update_accept();
void update_dismiss();
UpdateState update_state();
u32 update_progress();
UpdateInstallStep update_install_step();
const char *update_notes();
const char *update_error();

#endif
