#ifndef NUMC3DS_UPDATE_DOWNLOAD_H
#define NUMC3DS_UPDATE_DOWNLOAD_H

#include "../network/platform/https_client.h"
#include "numc3ds_update_channel.h"

/* UPDATE_RELEASE_ROOT in the Makefile */
inline constexpr char UpdateReleaseRoot[] = NUMC3DS_UPDATE_RELEASE_ROOT;
inline constexpr char UpdateManifestUrl[] = NUMC3DS_UPDATE_RELEASE_ROOT "latest/download/update-v1.manifest";
static_assert(sizeof(UpdateReleaseRoot) > sizeof("https://") && UpdateReleaseRoot[sizeof(UpdateReleaseRoot) - 2] == '/',
              "UPDATE_RELEASE_ROOT must be an https:// address ending in /");

bool update_download(const char *url, HttpsResponse &response, u32 timeout_ms, char *error, u32 error_size);

#endif
