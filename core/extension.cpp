#define NUMC3DS_EXTENSION_IMPLEMENTATION 1
#include "extension.h"

[[gnu::weak]] int numc3ds_extension_install_early_hooks() {
    return 0;
}
[[gnu::weak]] int numc3ds_extension_install_hooks() {
    return 0;
}
[[gnu::weak]] void numc3ds_extension_frame_begin() {
}
[[gnu::weak]] void numc3ds_extension_hud_tick(void *) {
}
[[gnu::weak]] void numc3ds_extension_profiler_flush() {
}
[[gnu::weak]] int numc3ds_extension_owns_profiler_hook(u32) {
    return 0;
}
[[gnu::weak]] int numc3ds_extension_install_profiler_probes() {
    return 0;
}
[[gnu::weak]] int numc3ds_extension_try_block(const void *, const int *, u8 *, u8 *,
                                                      u32) {
    return NUMC3DS_EXTENSION_NOT_HANDLED;
}
[[gnu::weak]] int numc3ds_extension_try_light(const void *, const int *, u8, u8 *,
                                                      u8 *) {
    return 0;
}
[[gnu::weak]] void numc3ds_extension_note_block_caller(const void *, u32) {
}
