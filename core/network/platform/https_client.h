#include <atomic>
#ifndef NUMC3DS_HTTPS_CLIENT_H
#define NUMC3DS_HTTPS_CLIENT_H

#include <3ds/types.h>

enum HttpsResult {
    HTTPS_OK,
    HTTPS_BUSY,
    HTTPS_CANCELLED,
    HTTPS_TIMEOUT,
    HTTPS_RESPONSE_TOO_LARGE,
    HTTPS_INVALID_ARGUMENT,
    HTTPS_PLATFORM_ERROR,
    HTTPS_INVALID_RESPONSE
};

enum HttpsMethod { HTTPS_GET, HTTPS_POST, HTTPS_DELETE };

enum HttpsOperation {
    HTTPS_OPERATION_NONE,
    HTTPS_OPERATION_SERVICE,
    HTTPS_OPERATION_INITIALIZE,
    HTTPS_OPERATION_OPEN,
    HTTPS_OPERATION_CERTIFICATE,
    HTTPS_OPERATION_HEADERS,
    HTTPS_OPERATION_UPLOAD,
    HTTPS_OPERATION_BEGIN,
    HTTPS_OPERATION_STATUS,
    HTTPS_OPERATION_RECEIVE,
    HTTPS_OPERATION_CLOSE,
    HTTPS_OPERATION_HANDSHAKE
};

struct HttpsRootCertificate {
    const u8 *bytes;
    u32 length;
};
using HttpsBodySink = bool (*)(void *context, const u8 *bytes, u32 length);

struct HttpsRequest {
    HttpsMethod method;
    const char *url;
    const char *bearer;
    const void *body;
    u32 body_length;
    u32 timeout_ms;
    const std::atomic<u32> *cancel;
    const HttpsRootCertificate *roots;
    u32 root_count;
};

struct HttpsResponse {
    u8 *bytes;
    u32 capacity;
    u32 length;
    u32 status;
    s32 platform_error;
    s32 tls_error;
    HttpsOperation operation;
    u32 reusable;
    HttpsBodySink sink{};
    void *sink_context{};
    char *redirect{};
    u32 redirect_capacity{};
};

/* call on a worker and keep request buffers alive until return
   response capacity includes the terminator; a concurrent request returns HTTPS_BUSY */
HttpsResult https_client_request(const HttpsRequest *request, HttpsResponse *response);
/* call from the worker that opened the connection */
void https_client_close();

#endif
