#include "http_response.h"
#include "../../util/string_util.h"

enum { HTTP_HEADER_LIMIT = 12288, HTTP_LINE_LIMIT = 4096, HTTP_INTERIM_LIMIT = 4 };
enum { LINE_COMPLETE = 1, LINE_TRUNCATED };

struct HttpReader {
    HttpStreamRead read;
    void *context;
    u8 bytes[1024];
    u32 position;
    u32 length;
    /* bytes read in the current header block: the response headers, one chunk-size line, or the trailers */
    u32 header_bytes;
};

static int refill(HttpReader *reader) {
    if (reader->position == reader->length) {
        int count = reader->read(reader->context, reader->bytes, sizeof(reader->bytes));
        if (count <= 0) {
            return count;
        }
        if (static_cast<u32>(count) > sizeof(reader->bytes)) {
            return -1;
        }
        reader->position = 0;
        reader->length = count;
    }
    return 1;
}

static int byte(HttpReader *reader, u8 *output) {
    const int result = refill(reader);
    if (result == 1) {
        *output = reader->bytes[reader->position++];
    }
    return result;
}

static int line(HttpReader *reader, char *text, u32 capacity, bool header = false) {
    u32 length = 0;
    bool truncated = false;
    bool colon_seen = false;
    for (;;) {
        u8 value;
        if (++reader->header_bytes > HTTP_HEADER_LIMIT || byte(reader, &value) != 1) {
            return 0;
        }
        if (value == '\r') {
            if (++reader->header_bytes > HTTP_HEADER_LIMIT || byte(reader, &value) != 1 || value != '\n') {
                return 0;
            }
            text[length] = 0;
            if (header && length && !colon_seen) {
                return 0;
            }
            return truncated ? LINE_TRUNCATED : LINE_COMPLETE;
        }
        if (!value || (value < 32 && value != '\t')) {
            return 0;
        }
        if (header && !colon_seen) {
            if (value == ':') {
                if (!length) {
                    return 0;
                }
                colon_seen = true;
            } else if (!http_token_character(static_cast<char>(value))) {
                return 0;
            }
        }
        if (length + 1 < capacity) {
            text[length++] = value;
        } else if (header) {
            // consume unused header values within the block limit without growing the capture buffer
            truncated = true;
        } else {
            return 0;
        }
    }
}

static int number(const char *text, u32 *output, u32 base, int extension) {
    u32 value = 0;
    u32 count = 0;
    for (; *text && !(extension && *text == ';'); text++) {
        u32 digit;
        if (*text >= '0' && *text <= '9') {
            digit = *text - '0';
        } else if (*text >= 'a' && *text <= 'f') {
            digit = *text - 'a' + 10;
        } else if (*text >= 'A' && *text <= 'F') {
            digit = *text - 'A' + 10;
        } else {
            return 0;
        }
        if (digit >= base || value > (UINT32_MAX - digit) / base) {
            return 0;
        }
        value = value * base + digit;
        count++;
    }
    *output = value;
    return count != 0;
}

int http_token_character(char value) {
    static const char symbols[] = "!#$%&'*+-.^_`|~";
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9') ||
           symbols[text_index_of(symbols, value)];
}

char *http_header_value(char *text) {
    char *colon = text + text_index_of(text, ':');
    if (!*colon || colon == text) {
        return nullptr;
    }
    *colon++ = 0;
    for (char *at = text; *at; at++) {
        if (!http_token_character(*at)) {
            return nullptr;
        }
    }
    while (*colon == ' ' || *colon == '\t') {
        colon++;
    }
    char *end = colon + text_len(colon);
    while (end > colon && (end[-1] == ' ' || end[-1] == '\t')) {
        *--end = 0;
    }
    return colon;
}

static HttpsResult copy_body(HttpReader *reader, HttpsResponse *response, u32 count) {
    const u32 available = response->capacity - response->length;
    if (count > available || (!response->sink && count == available)) {
        return HTTPS_RESPONSE_TOO_LARGE;
    }
    while (count) {
        if (refill(reader) != 1) {
            return HTTPS_INVALID_RESPONSE;
        }
        const u32 buffered = reader->length - reader->position;
        const u32 amount = buffered < count ? buffered : count;
        const u8 *bytes = reader->bytes + reader->position;
        if (response->sink) {
            if (!response->sink(response->sink_context, bytes, amount)) {
                return HTTPS_PLATFORM_ERROR;
            }
        } else {
            cp(response->bytes + response->length, bytes, amount);
        }
        reader->position += amount;
        response->length += amount;
        count -= amount;
    }
    if (!response->sink) {
        response->bytes[response->length] = 0;
    }
    return HTTPS_OK;
}

int http_field_has_token(char *value, const char *token) {
    int found = 0;
    while (*value) {
        char *end = value + text_index_of(value, ',');
        char *next = *end ? end + 1 : end;
        *end = 0;
        while (*value == ' ' || *value == '\t') {
            value++;
        }
        char *tail = value + text_len(value);
        while (tail > value && (tail[-1] == ' ' || tail[-1] == '\t')) {
            *--tail = 0;
        }
        found |= str_case_eq(value, token);
        value = next;
    }
    return found;
}

static HttpsResult complete(HttpReader *reader, HttpsResponse *response, int persistent) {
    response->reusable = persistent && reader->position == reader->length;
    return HTTPS_OK;
}

HttpsResult http_response_read(HttpStreamRead read, void *context, HttpsResponse *response) {
    HttpReader reader = {
        .read = read, .context = context, .bytes = {}, .position = {}, .length = {}, .header_bytes = {}};
    char text[HTTP_LINE_LIMIT];
    u32 content_length = 0;
    int has_length = 0;
    int chunked = 0;
    int persistent = 0;
    for (u32 interim = 0;; interim++) {
        if (interim == HTTP_INTERIM_LIMIT || !line(&reader, text, sizeof(text)) || text_len(text) < 12 ||
            (!text_starts_with(text, "HTTP/1.1 ") && !text_starts_with(text, "HTTP/1.0 "))) {
            return HTTPS_INVALID_RESPONSE;
        }
        response->status = 0;
        for (u32 index = 9; index < 12; index++) {
            if (text[index] < '0' || text[index] > '9') {
                return HTTPS_INVALID_RESPONSE;
            }
            response->status = response->status * 10 + text[index] - '0';
        }
        if (response->status < 100 || (text[12] && text[12] != ' ')) {
            return HTTPS_INVALID_RESPONSE;
        }
        has_length = chunked = 0;
        persistent = text[7] == '1';
        int close = 0;
        for (;;) {
            const int captured = line(&reader, text, sizeof(text), true);
            if (!captured) {
                return HTTPS_INVALID_RESPONSE;
            }
            if (!text[0]) {
                break;
            }
            char *value = http_header_value(text);
            if (!value) {
                if (captured == LINE_TRUNCATED) {
                    continue;
                }
                return HTTPS_INVALID_RESPONSE;
            }
            if (captured == LINE_TRUNCATED &&
                (str_case_eq(text, "content-length") || str_case_eq(text, "transfer-encoding") ||
                 str_case_eq(text, "content-encoding") || str_case_eq(text, "connection") ||
                 (response->redirect && response->status >= 300 && response->status < 400 &&
                  str_case_eq(text, "location")))) {
                return HTTPS_INVALID_RESPONSE;
            }
            if (str_case_eq(text, "content-length")) {
                u32 parsed;
                if (!number(value, &parsed, 10, 0) || (has_length && parsed != content_length)) {
                    return HTTPS_INVALID_RESPONSE;
                }
                content_length = parsed;
                has_length = 1;
            } else if (str_case_eq(text, "transfer-encoding")) {
                if (chunked || !str_case_eq(value, "chunked")) {
                    return HTTPS_INVALID_RESPONSE;
                }
                chunked = 1;
            } else if (str_case_eq(text, "content-encoding") && !str_case_eq(value, "identity")) {
                return HTTPS_INVALID_RESPONSE;
            } else if (str_case_eq(text, "connection")) {
                char tokens[HTTP_LINE_LIMIT];
                cp(tokens, value, text_len(value) + 1);
                close |= http_field_has_token(tokens, "close");
                persistent |= http_field_has_token(value, "keep-alive");
            } else if (response->redirect && response->status >= 300 && response->status < 400 &&
                       str_case_eq(text, "location") &&
                       !copy_text_checked(response->redirect, response->redirect_capacity, value)) {
                return HTTPS_INVALID_RESPONSE;
            }
        }
        persistent &= !close;
        if (has_length && chunked) {
            return HTTPS_INVALID_RESPONSE;
        }
        if (response->status == 101) {
            return HTTPS_INVALID_RESPONSE;
        }
        if (response->status >= 200) {
            break;
        }
    }
    if ((response->redirect && response->redirect[0]) || (response->sink && response->status != 200)) {
        return HTTPS_OK;
    }
    if (response->status == 204 || response->status == 304) {
        return complete(&reader, response, persistent);
    }
    if (chunked) {
        for (;;) {
            reader.header_bytes = 0;
            u32 count;
            if (!line(&reader, text, sizeof(text)) || !number(text, &count, 16, 1)) {
                return HTTPS_INVALID_RESPONSE;
            }
            if (!count) {
                do {
                    if (!line(&reader, text, sizeof(text), true)) {
                        return HTTPS_INVALID_RESPONSE;
                    }
                } while (text[0]);
                return complete(&reader, response, persistent);
            }
            HttpsResult result = copy_body(&reader, response, count);
            if (result != HTTPS_OK) {
                return result;
            }
            u8 cr, lf;
            if (byte(&reader, &cr) != 1 || byte(&reader, &lf) != 1 || cr != '\r' || lf != '\n') {
                return HTTPS_INVALID_RESPONSE;
            }
        }
    }
    if (has_length) {
        HttpsResult result = copy_body(&reader, response, content_length);
        return result == HTTPS_OK ? complete(&reader, response, persistent) : result;
    }
    if (response->sink) {
        return HTTPS_INVALID_RESPONSE;
    }
    for (;;) {
        u8 value;
        int result = byte(&reader, &value);
        if (result == 0) {
            return HTTPS_OK;
        }
        if (result < 0) {
            return HTTPS_INVALID_RESPONSE;
        }
        if (response->length + 1 >= response->capacity) {
            return HTTPS_RESPONSE_TOO_LARGE;
        }
        response->bytes[response->length++] = value;
        response->bytes[response->length] = 0;
    }
}
