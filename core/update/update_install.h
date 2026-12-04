#ifndef NUMC3DS_UPDATE_INSTALL_H
#define NUMC3DS_UPDATE_INSTALL_H

#include "update_manifest.h"
#include <atomic>

enum class UpdateInstallResult { Failed, RollbackFailed, Complete };
UpdateInstallResult update_install(UpdateManifest &manifest, std::atomic<u32> &progress, char *error, u32 error_size);

#endif
