#include "websocket_handshake.h"
#include "../auth/base64.h"
#include "../auth/bearssl/inc/bearssl_hash.h"
#include "../platform/http_response.h"
#include "../../util/string_util.h"

namespace automation {
namespace {

constexpr std::string_view whitespace = " \t\r\n";
constexpr char websocket_guid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
constexpr size_t max_uri_bytes = 4095;

bool is_http_text(std::string_view text) {
    for (const unsigned char byte : text) {
        if ((byte < 32 && byte != '\t') || byte == 127) {
            return false;
        }
    }
    return true;
}

}

bool parse_websocket_endpoint(std::string_view uri, WebSocketEndpoint &endpoint) {
    const size_t first = uri.find_first_not_of(whitespace);
    if (first == std::string_view::npos) {
        return false;
    }
    uri = uri.substr(first, uri.find_last_not_of(whitespace) - first + 1);
    if (uri.starts_with(WebSocketScheme)) {
        uri.remove_prefix(WebSocketScheme.size());
    } else if (uri.find("://") != std::string_view::npos) {
        return false;
    }
    if (uri.empty() || uri.size() > max_uri_bytes || uri.find('#') != std::string_view::npos) {
        return false;
    }
    for (const unsigned char byte : uri) {
        if (byte <= 32 || byte == 127) {
            return false;
        }
    }
    const size_t slash = uri.find('/');
    const auto authority = uri.substr(0, slash);
    if (authority.find_first_of("@[]?") != std::string_view::npos) {
        return false;
    }
    const size_t colon = authority.find(':');
    const auto host = authority.substr(0, colon);
    if (host.empty() || host.size() > MaxWebSocketHostBytes) {
        return false;
    }
    unsigned port = 80;
    if (colon != std::string_view::npos) {
        port = 0;
        for (const char digit : authority.substr(colon + 1)) {
            if (digit < '0' || digit > '9' || port > (65535u - static_cast<unsigned>(digit - '0')) / 10) {
                return false;
            }
            port = port * 10 + static_cast<unsigned>(digit - '0');
        }
        if (!port) {
            return false;
        }
    }
    endpoint = {uri, authority, host, slash == std::string_view::npos ? "/" : uri.substr(slash), static_cast<u16>(port)};
    return true;
}

bool make_websocket_handshake(std::span<const u8, 16> nonce, WebSocketHandshake &handshake) {
    u32 key_length;
    if (!base64_encode(nonce.data(), nonce.size(), handshake.key, sizeof(handshake.key), &key_length)) {
        return false;
    }
    br_sha1_context sha1;
    br_sha1_init(&sha1);
    br_sha1_update(&sha1, handshake.key, key_length);
    br_sha1_update(&sha1, websocket_guid, sizeof(websocket_guid) - 1);
    u8 digest[20];
    br_sha1_out(&sha1, digest);
    u32 accept_length;
    return base64_encode(digest, sizeof(digest), handshake.accept, sizeof(handshake.accept), &accept_length);
}

size_t write_websocket_upgrade(std::span<char> bytes, const WebSocketEndpoint &endpoint,
                              const WebSocketHandshake &handshake, std::string_view subprotocol) {
    for (const char value : subprotocol) {
        if (!http_token_character(value)) {
            return 0;
        }
    }
    const std::string_view fields[] = {
        "GET ", endpoint.path, " HTTP/1.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nHost: ",
        endpoint.authority, "\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: ", handshake.key, "\r\n",
        subprotocol.empty() ? "" : "Sec-WebSocket-Protocol: ", subprotocol, subprotocol.empty() ? "" : "\r\n", "\r\n",
    };
    size_t length = 0;
    for (const auto field : fields) {
        if (field.size() > bytes.size() - length) {
            return 0;
        }
        if (!field.empty()) {
            cp(bytes.data() + length, field.data(), static_cast<u32>(field.size()));
        }
        length += field.size();
    }
    return length;
}

UpgradeResult read_websocket_upgrade(std::span<char> bytes, const WebSocketHandshake &handshake,
                                     std::string_view subprotocol, size_t &consumed) {
    consumed = 0;
    const std::string_view response(bytes.data(), bytes.size());
    const size_t end = response.find("\r\n\r\n");
    if (end == std::string_view::npos) {
        return UpgradeResult::Incomplete;
    }
    const size_t first_line = response.find("\r\n");
    const auto status = response.substr(0, first_line);
    if (!status.starts_with("HTTP/1.1 101") || (status.size() > 12 && status[12] != ' ') || !is_http_text(status)) {
        return UpgradeResult::Invalid;
    }
    bool upgrade = false;
    bool connection = false;
    bool accept = false;
    bool protocol = false;
    for (size_t offset = first_line + 2; offset < end;) {
        const size_t line_end = response.find("\r\n", offset);
        if (!is_http_text(response.substr(offset, line_end - offset))) {
            return UpgradeResult::Invalid;
        }
        bytes[line_end] = 0;
        char *name = bytes.data() + offset;
        char *value = http_header_value(name);
        if (!value) {
            return UpgradeResult::Invalid;
        }
        if (str_case_eq(name, "Upgrade")) {
            upgrade |= http_field_has_token(value, "websocket");
        } else if (str_case_eq(name, "Connection")) {
            connection |= http_field_has_token(value, "upgrade");
        } else if (str_case_eq(name, "Sec-WebSocket-Accept")) {
            if (accept || !streq(value, handshake.accept)) {
                return UpgradeResult::Invalid;
            }
            accept = true;
        } else if (str_case_eq(name, "Sec-WebSocket-Protocol")) {
            if (protocol || subprotocol.empty() || subprotocol != value) {
                return UpgradeResult::Invalid;
            }
            protocol = true;
        } else if (str_case_eq(name, "Sec-WebSocket-Extensions")) {
            return UpgradeResult::Invalid;
        }
        offset = line_end + 2;
    }
    if (!upgrade || !connection || !accept || protocol != !subprotocol.empty()) {
        return UpgradeResult::Invalid;
    }
    consumed = end + 4;
    return UpgradeResult::Ready;
}

}
