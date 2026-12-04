#include "runtime/atomic_transition.h"
#include <atomic>
#include "https_client.h"
#include "tls_connection.h"
#include "http_response.h"
#include "../../util/string_util.h"

enum { HTTPS_POST_LIMIT = 4096, HTTPS_TIMEOUT_LIMIT_MS = 30000, HTTPS_DOWNLOAD_TIMEOUT_LIMIT_MS = 180000 };

constinit static std::atomic<u32> request_active{};
constinit static TlsConnection *idle_connection{};

void https_client_close() {
    tls_connection_close(idle_connection);
    idle_connection = nullptr;
}

struct HttpsUrl {
    char host[256];
    const char *path;
    u16 port;
};

static int parse_url(const char *text, HttpsUrl *url) {
    if (!text || !text_starts_with(text, "https://")) {
        return 0;
    }
    text += 8;
    u32 length = 0;
    while (*text && *text != '/' && *text != ':') {
        char value = *text++;
        if (!((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9') ||
              value == '.' || value == '-') ||
            length + 1 >= sizeof(url->host)) {
            return 0;
        }
        url->host[length++] = value;
    }
    if (!length) {
        return 0;
    }
    url->host[length] = 0;
    url->port = 443;
    if (*text == ':') {
        u32 port = 0;
        u32 digits = 0;
        text++;
        while (*text >= '0' && *text <= '9') {
            port = port * 10 + *text++ - '0';
            if (port > 65535 || ++digits > 5) {
                return 0;
            }
        }
        if (!digits || !port) {
            return 0;
        }
        url->port = port;
    }
    if (*text && *text != '/') {
        return 0;
    }
    url->path = *text ? text : "/";
    for (; *text; text++) {
        if (static_cast<u8>(*text) <= 32 || *text == 127 || *text == '#') {
            return 0;
        }
    }
    return 1;
}

static int header_value(const char *value) {
    u32 length = 0;
    while (*value) {
        if (static_cast<u8>(*value) < 32 || *value == 127 || ++length >= 120) {
            return 0;
        }
        value++;
    }
    return 1;
}

static int write_request(TlsConnection *connection, const HttpsUrl *url, const HttpsRequest *request) {
    static const char *const methods[] = {"GET ", "POST ", "DELETE "};
    char header[4096] = {};
    if (!append_text_checked(header, sizeof(header), methods[request->method]) ||
        !append_text_checked(header, sizeof(header), url->path) ||
        !append_text_checked(header, sizeof(header), " HTTP/1.1\r\nHost: ") ||
        !append_text_checked(header, sizeof(header), url->host)) {
        return 0;
    }
    if (url->port != 443 &&
        (!append_text_checked(header, sizeof(header), ":") || !append_u32_checked(header, sizeof(header), url->port))) {
        return 0;
    }
    if (!append_text_checked(header, sizeof(header),
                             "\r\nUser-Agent: NuMC3DS/1\r\nAccept: application/json\r\n"
                             "Accept-Encoding: identity\r\nConnection: keep-alive\r\n")) {
        return 0;
    }
    if (request->bearer &&
        (!header_value(request->bearer) || !append_text_checked(header, sizeof(header), "Authorization: Bearer ") ||
         !append_text_checked(header, sizeof(header), request->bearer) ||
         !append_text_checked(header, sizeof(header), "\r\n"))) {
        return 0;
    }
    if (request->method == HTTPS_POST || request->body_length) {
        if (!append_text_checked(header, sizeof(header), "Content-Type: application/json\r\nContent-Length: ") ||
            !append_u32_checked(header, sizeof(header), request->body_length) ||
            !append_text_checked(header, sizeof(header), "\r\n")) {
            return 0;
        }
    }
    if (!append_text_checked(header, sizeof(header), "\r\n") ||
        !tls_connection_write(connection, header, text_len(header))) {
        return 0;
    }
    return !request->body_length || tls_connection_write(connection, request->body, request->body_length);
}

static int read_response(void *context, void *bytes, u32 capacity) {
    return tls_connection_read(static_cast<TlsConnection *>(context), bytes, capacity);
}

HttpsResult https_client_request(const HttpsRequest *request, HttpsResponse *response) {
    HttpsUrl url;
    if (!request || !response || (!response->sink && (!response->bytes || response->capacity < 2)) ||
        (response->redirect && !response->redirect_capacity) || !parse_url(request->url, &url) ||
        static_cast<u32>(request->method) > HTTPS_DELETE || !request->timeout_ms ||
        request->timeout_ms > (response->sink ? HTTPS_DOWNLOAD_TIMEOUT_LIMIT_MS : HTTPS_TIMEOUT_LIMIT_MS) ||
        request->body_length > HTTPS_POST_LIMIT ||
        (request->body_length && !request->body) || !request->roots || !request->root_count) {
        return HTTPS_INVALID_ARGUMENT;
    }
    response->length = 0;
    response->status = 0;
    response->platform_error = 0;
    response->tls_error = 0;
    response->operation = HTTPS_OPERATION_NONE;
    response->reusable = 0;
    if (response->bytes) {
        response->bytes[0] = 0;
    }
    if (response->redirect) {
        response->redirect[0] = 0;
    }
    if (!numc3ds::try_transition(request_active, 0, 1, std::memory_order_acq_rel, std::memory_order_acquire)) {
        return HTTPS_BUSY;
    }
    TlsConnection *connection = idle_connection;
    idle_connection = nullptr;
    HttpsResult outcome = HTTPS_OK;
    if (!tls_connection_reuse(connection, request, response, url.host, url.port)) {
        tls_connection_close(connection);
        connection = nullptr;
        outcome = tls_connection_open(&connection, request, response, url.host, url.port);
    }
    if (outcome != HTTPS_OK) {
        goto cleanup;
    }
    response->operation = HTTPS_OPERATION_BEGIN;
    if (!write_request(connection, &url, request)) {
        outcome = tls_connection_error(connection);
        goto cleanup;
    }
    response->operation = HTTPS_OPERATION_RECEIVE;
    outcome = http_response_read(read_response, connection, response);
    if (outcome != HTTPS_OK && (response->platform_error || response->tls_error)) {
        outcome = tls_connection_error(connection);
    }
cleanup:
    if (outcome == HTTPS_OK && response->reusable) {
        tls_connection_release(connection);
        idle_connection = connection;
    } else {
        tls_connection_close(connection);
    }
    std::atomic_store_explicit(&request_active, 0, std::memory_order_release);
    if (outcome == HTTPS_OK) {
        response->operation = HTTPS_OPERATION_NONE;
    }
    return outcome;
}
