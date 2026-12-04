#ifndef NUMC3DS_TLS_CONNECTION_H
#define NUMC3DS_TLS_CONNECTION_H

#include "https_client.h"

struct TlsConnection;

/* only use the connection from its worker, request and response records are borrowed until release */
HttpsResult tls_connection_open(TlsConnection **connection, const HttpsRequest *request, HttpsResponse *response,
                                     const char *host, u16 port);
int tls_connection_reuse(TlsConnection *connection, const HttpsRequest *request, HttpsResponse *response,
                         const char *host, u16 port);
void tls_connection_release(TlsConnection *connection);
int tls_connection_read(TlsConnection *connection, void *bytes, u32 length);
int tls_connection_write(TlsConnection *connection, const void *bytes, u32 length);
HttpsResult tls_connection_error(TlsConnection *connection);
void tls_connection_close(TlsConnection *connection);

#endif
