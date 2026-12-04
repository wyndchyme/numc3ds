#ifndef NUMC3DS_UPDATE_DOWNLOAD_H
#define NUMC3DS_UPDATE_DOWNLOAD_H

#include "../network/platform/https_client.h"

inline constexpr char UpdateReleaseRoot[] = "https://github.com/ItsPoofy/NuMC3DS-Releases/releases/";

bool update_download(const char *url, HttpsResponse &response, u32 timeout_ms, char *error, u32 error_size);

#endif
