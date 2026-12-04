#ifndef NUMC3DS_WEBSOCKET_HANDSHAKE_H
#define NUMC3DS_WEBSOCKET_HANDSHAKE_H

#include <3ds/types.h>
#include <span>
#include <string_view>

namespace automation {

inline constexpr unsigned MaxWebSocketHostBytes = 253;
inline constexpr std::string_view WebSocketScheme = "ws://";

struct WebSocketEndpoint {
    std::string_view uri;
    std::string_view authority;
    std::string_view host;
    std::string_view path;
    u16 port;
};

struct WebSocketHandshake {
    char key[25];
    char accept[29];
};

enum class UpgradeResult { Incomplete, Invalid, Ready };

// Endpoint views borrow the input URI, the authority includes an explicit port
bool parse_websocket_endpoint(std::string_view uri, WebSocketEndpoint &endpoint);
bool make_websocket_handshake(std::span<const u8, 16> nonce, WebSocketHandshake &handshake);
size_t write_websocket_upgrade(std::span<char> bytes, const WebSocketEndpoint &endpoint,
                              const WebSocketHandshake &handshake, std::string_view subprotocol);
// a complete response is split into fields in place, any bytes after the headers remain available to the frame reader
UpgradeResult read_websocket_upgrade(std::span<char> bytes, const WebSocketHandshake &handshake,
                                     std::string_view subprotocol, size_t &consumed);

}

#endif
