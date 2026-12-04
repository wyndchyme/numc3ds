#ifndef NUMC3DS_HTTP_RESPONSE_H
#define NUMC3DS_HTTP_RESPONSE_H

#include "https_client.h"

using HttpStreamRead = int (*)(void *context, void *bytes, u32 capacity);
int http_token_character(char value);
char *http_header_value(char *line);
int http_field_has_token(char *value, const char *token);
HttpsResult http_response_read(HttpStreamRead read, void *context, HttpsResponse *response);

#endif
