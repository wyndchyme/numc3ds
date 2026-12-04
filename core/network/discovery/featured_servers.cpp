#include "featured_servers.h"

namespace {
constexpr ServerEntry servers[] = {
    {.name = "3DSMP", .address = "98.142.15.103", .port = 25685},
    {.name = "Citra Network", .address = "mc.playcitra.net", .port = 19132},
};
constexpr const char *icons[] = {"numc3ds/ui/3dsmp.png", "numc3ds/ui/citra-network.png"};
static_assert(sizeof(servers) / sizeof(servers[0]) == featured_server_count);
static_assert(sizeof(icons) / sizeof(icons[0]) == featured_server_count);
}  // namespace

const ServerEntry *featured_server(u32 index) {
    return index < featured_server_count ? &servers[index] : nullptr;
}

const char *featured_server_icon(u32 index) {
    return index < featured_server_count ? icons[index] : nullptr;
}
