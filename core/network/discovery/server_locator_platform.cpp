#include "server_locator_platform.h"
#include "../platform/soc_udp_backend.h"
#include "../protocol/protocol.h"
#include "../../state.h"

constinit static ServerLocator locator{};
constinit static u8 initialized{};

static void *locator_allocate(u32 size) {
    return s && s->host.heap_alloc ? s->host.heap_alloc(size) : nullptr;
}

static void locator_release(void *memory) {
    if (memory && s && s->host.heap_free) {
        s->host.heap_free(memory);
    }
}

ServerLocator *server_locator_platform_instance() {
    if (!initialized) {
        server_locator_init(&locator, soc_udp_locator_ipv4_backend(), soc_udp_locator_ipv6_backend(), locator_allocate,
                            locator_release, soc_udp_enumerate_ipv4_broadcasts, nullptr);
        initialized = 1;
    }
    return &locator;
}

int server_locator_platform_find(u64 guid, u32 now_ms) {
    return server_locator_find_servers(server_locator_platform_instance(), GAME_PORT, GAME_PORT_V6, guid, now_ms);
}

void server_locator_platform_stop() {
    if (!initialized) {
        return;
    }
    server_locator_stop_finding_servers(&locator);
    server_locator_deactivate(&locator);
}

void server_locator_platform_destroy() {
    if (!initialized) {
        return;
    }
    server_locator_destroy(&locator);
    initialized = 0;
}
