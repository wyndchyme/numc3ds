#include "wireless_handoff.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"
#include "../session/transport_selector.h"
#include "../session/ip_host_service.h"
#include "network_access.h"
#include "../protocol/protocol.h"

constinit static NuMC3DS_Hook scan_hook{};
constinit static NuMC3DS_Hook screen_update_hook{};
constinit static NuMC3DS_Hook start_hook{};
constinit static NuMC3DS_Hook initialize_hook{};
constinit static NuMC3DS_Hook create_hook{};
constinit static NuMC3DS_Hook poll_hook{};
constinit static NuMC3DS_Hook availability_hook{};
constinit static void *browser_screen{};
constinit static int released{};

static u32 on_start_scan(void *context) {
    return (reinterpret_cast<u32 (*)(void *)>(SEAM_LocalWirelessNetwork_getScanGeneration))(context);
}

static void on_screen_update(void *) {
}

static int on_start(void *) {
    return 0;
}

static void on_initialize(void *) {
}
static int on_create_network(void *) {
    return 0;
}
static int on_poll_status(void *, u32) {
    return ip_host_service_is_host() || transport_selector_kind() == TRANSPORT_IP;
}

static void on_availability(void *flags) {
    u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    int needs_ip = browser_screen || ip_host_service_is_host() || transport_selector_kind() == TRANSPORT_IP;
    int ready = needs_ip && network_access_update(now) == DATAGRAM_OK;
    if (flags) {
        *static_cast<u32 *>(flags) |= 1u;
        if (ready) {
            *static_cast<u32 *>(flags) |= 4u;
        }
    }
}

static int install_simple_hook(NuMC3DS_Hook *hook, u32 target, u32 replacement, u32 first, u32 second, int failure) {
    zero(hook, sizeof(*hook));
    hook->target = target;
    hook->replacement = replacement;
    hook->expected[0] = first;
    hook->expected[1] = second;
    return s->host.install_hook(hook) ? failure : 0;
}

int wireless_handoff_install() {
    zero(&scan_hook, sizeof(scan_hook));
    scan_hook.target = SEAM_LocalWirelessNetwork_startScanRefresh;
    scan_hook.replacement = reinterpret_cast<u32>(on_start_scan);
    scan_hook.expected[0] = 0xE92D43F8u;
    scan_hook.expected[1] = 0xE2801B01u;
    if (s->host.install_hook(&scan_hook)) {
        return -93;
    }
    zero(&screen_update_hook, sizeof(screen_update_hook));
    screen_update_hook.target = SEAM_JoinScreen_update;
    screen_update_hook.replacement = reinterpret_cast<u32>(on_screen_update);
    screen_update_hook.expected[0] = 0xE92D41F0u;
    screen_update_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&screen_update_hook)) {
        return -94;
    }
    if (install_simple_hook(&start_hook, SEAM_LocalWirelessNetwork_start, reinterpret_cast<u32>(on_start), 0xE92D4070u,
                            0xE1A05000u, -95)) {
        return -95;
    }
    if (install_simple_hook(&initialize_hook, SEAM_LocalWirelessNetwork_initialize,
                            reinterpret_cast<u32>(on_initialize), 0xE92D47F0u, 0xE1A04000u, -113)) {
        return -113;
    }
    if (install_simple_hook(&create_hook, SEAM_LocalWirelessNetwork_createNetwork,
                            reinterpret_cast<u32>(on_create_network), 0xE92D4010u, 0xE1A04000u, -114)) {
        return -114;
    }
    if (install_simple_hook(&poll_hook, SEAM_LocalWirelessNetwork_pollConnectionStatus,
                            reinterpret_cast<u32>(on_poll_status), 0xE92D4070u, 0xE24DD030u, -115)) {
        return -115;
    }
    return install_simple_hook(&availability_hook, SEAM_LocalWirelessNetwork_getAvailabilityFlags,
                               reinterpret_cast<u32>(on_availability), 0xE92D4070u, 0xE1A04000u, -116);
}

void wireless_handoff_begin(void *screen) {
    browser_screen = screen;
    released = 0;
}

int wireless_handoff_ready(void *screen) {
    if (!screen || browser_screen != screen) {
        return 0;
    }
    if (released) {
        return 1;
    }
    void *wireless = reinterpret_cast<void *(*)()>(SEAM_LocalWirelessNetwork_getOrCreate)();
    if (wireless) {
        reinterpret_cast<void (*)(void *)>(SEAM_LocalWirelessNetwork_finalizeByState)(wireless);
    }
    released = 1;
    return 1;
}

void wireless_handoff_end(void *screen) {
    if (screen && browser_screen == screen) {
        browser_screen = nullptr;
        released = 0;
    }
}
