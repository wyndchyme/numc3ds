#include "update_download.h"
#include "update_trust.h"
#include "../network/platform/network_access.h"
#include "../seams.h"
#include "../util/string_util.h"
#include <3ds.h>

namespace {
constexpr u32 wifi_timeout_ms = 20000;
constexpr s64 wifi_poll_ns = 250000000;

bool allowed_url(const char *url) {
    return text_starts_with(url, UpdateReleaseRoot) ||
           text_starts_with(url, "https://release-assets.githubusercontent.com/") ||
           text_starts_with(url, "https://objects.githubusercontent.com/");
}

void describe_error(char *error, u32 size, HttpsResult result, const HttpsResponse &response) {
    const char *message = "Could not connect to GitHub.";
    if (result == HTTPS_OK) {
        message = response.status >= 300 && response.status < 400 ? "GitHub sent an unsupported redirect." :
                                                                  "GitHub returned HTTP ";
    } else if (result == HTTPS_BUSY) {
        message = "Another network request is active.";
    } else if (result == HTTPS_TIMEOUT) {
        message = "The GitHub request timed out.";
    } else if (response.tls_error) {
        message = "Could not establish a secure connection to GitHub. TLS error ";
    } else if (result == HTTPS_INVALID_RESPONSE) {
        message = "GitHub returned an invalid HTTP response.";
    } else if (result == HTTPS_RESPONSE_TOO_LARGE) {
        message = "The GitHub response exceeds the download size limit.";
    } else if (response.operation == HTTPS_OPERATION_INITIALIZE) {
        message = "Could not initialize secure networking.";
    } else if (response.operation == HTTPS_OPERATION_CERTIFICATE) {
        message = "Could not load the GitHub trust certificates.";
    }
    copy_text_checked(error, size, message);
    if (result == HTTPS_OK && (response.status < 300 || response.status >= 400)) {
        append_u32_checked(error, size, response.status);
    } else if (response.tls_error && result == HTTPS_PLATFORM_ERROR) {
        append_u32_checked(error, size, static_cast<u32>(response.tls_error));
    } else if (response.platform_error) {
        append_text_checked(error, size, " Network error ");
        append_u32_checked(error, size, static_cast<u32>(response.platform_error));
    }
}
}

bool update_download(const char *url, HttpsResponse &response, u32 timeout_ms, char *error, u32 error_size) {
    char current[3072], redirect[3072];
    if (!copy_text_checked(current, sizeof(current), url)) {
        copy_text_checked(error, error_size, "The update address is too long.");
        return false;
    }
    auto clock_ms = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS);
    const u32 started = clock_ms();
    int access;
    do {
        access = network_access_update(clock_ms());
        if (access != DATAGRAM_WOULD_BLOCK) {
            break;
        }
        svcSleepThread(wifi_poll_ns);
    } while (clock_ms() - started < wifi_timeout_ms);
    if (access != DATAGRAM_OK) {
        copy_text_checked(error, error_size, access == DATAGRAM_WOULD_BLOCK ?
                          "Connecting to Wi-Fi timed out." : "Could not connect to Wi-Fi.");
        return false;
    }
    response.redirect = redirect;
    response.redirect_capacity = sizeof(redirect);
    const HttpsRequest request{
        .method = HTTPS_GET,
        .url = current,
        .bearer = nullptr,
        .body = nullptr,
        .body_length = 0,
        .timeout_ms = timeout_ms,
        .cancel = nullptr,
        .roots = update_roots,
        .root_count = sizeof(update_roots) / sizeof(update_roots[0]),
    };
    HttpsResult result = HTTPS_OK;
    for (u32 hop = 0; hop < 5 && allowed_url(current); ++hop) {
        result = https_client_request(&request, &response);
        if (result != HTTPS_OK) {
            break;
        }
        if (response.status == 200) {
            response.redirect = nullptr;
            return true;
        }
        if ((response.status != 301 && response.status != 302 && response.status != 303 &&
             response.status != 307 && response.status != 308) ||
            !copy_text_checked(current, sizeof(current), redirect)) {
            break;
        }
    }
    response.redirect = nullptr;
    describe_error(error, error_size, result, response);
    return false;
}
