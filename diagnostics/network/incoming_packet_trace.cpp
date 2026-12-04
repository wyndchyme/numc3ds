#include <3ds.h>
#include "incoming_packet_trace.h"
#include "../network_debug.h"

void diagnostic_incoming_packet_begin(IncomingPacketTrace *trace, const NativeGstdString *packet) {
    if (!net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    const char *data;
    u32 length;
    if (!native_string_view(packet, &data, &length) || !length) {
        return;
    }
    u32 id = 0;
    for (u32 index = 0; index < length && index < 5; index++) {
        const u8 byte = static_cast<u8>(data[index]);
        id |= static_cast<u32>(byte & 0x7F) << (index * 7);
        if (!(byte & 0x80)) {
            trace->id = id;
            trace->bytes = length;
            trace->started = svcGetSystemTick();
            return;
        }
    }
}

void diagnostic_incoming_packet_end(IncomingPacketTrace *trace) {
    const u64 started = trace->started;
    trace->started = 0;
    if (!started || !net_log_enabled(NET_LOG_INFO)) {
        return;
    }
    const u64 elapsed = svcGetSystemTick() - started;
    if (elapsed < SYSCLOCK_ARM11 / 20) {
        return;
    }
    if (net_log_open(NET_LOG_INFO, "packet", "slow-dispatch")) {
        net_log_hex("id", trace->id);
        net_log_dec("bytes", trace->bytes);
        net_log_dec("ms", static_cast<u32>(elapsed * 1000 / SYSCLOCK_ARM11));
        net_log_close();
    }
}
