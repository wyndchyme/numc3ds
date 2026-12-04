#include "ui_sound_samples.h"
#include "../hook_manager.h"
#include "../seams.h"
#include "../rt.h"

enum { FMOD_CREATESTREAM = 0x80, FMOD_CREATESAMPLE = 0x100 };
using CreateSoundFn = int (*)(void *, const char *, u32, void *, void **);

static int create_sound(void *system, const char *path, u32 mode, void *extra, void **sound) {
    for (const char *part = path; part && *part; part++) {
        static const char directory[] = "/sounds/ui/";
        unsigned i = 0;
        while (directory[i] && part[i] == directory[i]) {
            i++;
        }
        if (!directory[i]) {
            mode = (mode & ~FMOD_CREATESTREAM) | FMOD_CREATESAMPLE;
            return (reinterpret_cast<CreateSoundFn>(SEAM_FMOD_System_CreateSound))(system, path, mode, extra, sound);
        }
    }
    return (reinterpret_cast<CreateSoundFn>(SEAM_FMOD_System_CreateStream))(system, path, mode, extra, sound);
}

int ui_sound_samples_install() {
    return hook_manager_patch_call(SEAM_SoundSystemFMOD_createStreamCall, 0xEB099F01u,
                                   reinterpret_cast<u32>(create_sound));
}
