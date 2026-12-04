#include "../../core/audio/music_path.h"
#include "../../core/seams.h"

using LoadSoundFn = int(__attribute__((pcs("aapcs-vfp"))) *)(void *, void *, int, int, float, int);

/* the catalog is loaded before native.bin, so deferral must be present in code.ips */
[[gnu::section(".patch_targets"), gnu::used, gnu::noinline, gnu::pcs("aapcs-vfp")]] int numc3ds_preload_sound(
    void *backend, void *name, int stream, int custom_path, float distance, int spatial) asm("numc3ds_preload_sound");
[[gnu::section(".patch_targets"), gnu::used, gnu::noinline, gnu::pcs("aapcs-vfp")]] int numc3ds_preload_sound(
    void *backend, void *name, int stream, int custom_path, float distance, int spatial) {
    if (music_path_compare(name) == 0) {
        return 1;
    }
    return (reinterpret_cast<LoadSoundFn>(SEAM_SoundSystemFMOD_load))(backend, name, stream, custom_path, distance,
                                                                      spatial);
}
