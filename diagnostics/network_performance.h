#ifndef NUMC3DS_NETWORK_PERFORMANCE_H
#define NUMC3DS_NETWORK_PERFORMANCE_H
#include "../core/rt.h"
#include "network_debug.h"

enum NetworkPerformanceScope {
    NET_PERF_UPDATE,
    NET_PERF_UPLOAD,
    NET_PERF_CHUNK,
    NET_PERF_ENCRYPT,
    NET_PERF_DECRYPT,
    NET_PERF_PLAYER_TICK,
    NET_PERF_MAP,
    NET_PERF_SCOPE_COUNT
};
int network_performance_install();
u32 network_performance_begin();
void network_performance_record(NetworkPerformanceScope scope, u32 started, u32 bytes);
void network_performance_packet(u32 id);
void network_performance_report(void *handler);
void network_performance_worker_record(int encrypt, u32 started);
#endif
