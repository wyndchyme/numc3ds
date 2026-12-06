#ifndef NUMC3DS_UPDATE_INSTALL_H
#define NUMC3DS_UPDATE_INSTALL_H

#include "update_manifest.h"
#include "update_service.h"
#include <atomic>

/* the read buffer used to hash installed files; larger means fewer SD reads */
constexpr u32 UpdateVerifyBufferBytes = 64 * 1024;

struct UpdateInstallProgress {
    std::atomic<u32> percent;
    std::atomic<UpdateInstallStep> step;
};

enum class UpdateInstallResult { Failed, RollbackFailed, Complete };
/* verify_buffer may be null (an 8 KB stack buffer is used then) */
UpdateInstallResult update_install(UpdateManifest &manifest, UpdateInstallProgress &progress, u8 *verify_buffer,
                                   u32 verify_buffer_size, char *error, u32 error_size);

#endif
