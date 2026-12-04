#include <3ds.h>
#include <atomic>
#include "../../seams.h"
#include "server_address.h"
#include "../platform/soc_udp_backend.h"
#include "../invites/invite_code.h"
#include "../../util/string_util.h"

enum {
    SERVER_ADDRESS_CACHE_COUNT = 8,
    SERVER_ADDRESS_TEXT_BYTES = 96,
    SERVER_ADDRESS_RETRY_MS = 10000,
    SERVER_ADDRESS_WORKER_STACK_SIZE = 0x2000,
};

struct ServerAddressCacheEntry {
    char hostname[SERVER_ADDRESS_TEXT_BYTES];
    DatagramEndpoint endpoint;
    u8 used;
};

constinit static ServerAddressCacheEntry address_cache[SERVER_ADDRESS_CACHE_COUNT]{};
constinit static u32 address_cache_next{};

struct ServerAddressJob {
    char hostname[SERVER_ADDRESS_TEXT_BYTES];
    u16 port;
    std::atomic<u8> state;
    u32 retry_at_ms;
};

enum { SERVER_ADDRESS_JOB_EMPTY, SERVER_ADDRESS_JOB_PENDING, SERVER_ADDRESS_JOB_RUNNING, SERVER_ADDRESS_JOB_FAILED };

constinit static ServerAddressJob address_jobs[SERVER_ADDRESS_CACHE_COUNT]{};
alignas(8) static u64 address_worker_stack[SERVER_ADDRESS_WORKER_STACK_SIZE / sizeof(u64)];
constinit static u32 address_worker_handle{};
constinit static std::atomic<u32> resolver_lock{};
constinit static std::atomic_flag cache_lock{};

static void resolver_lock_acquire() {
    while (std::atomic_exchange_explicit(&resolver_lock, 1u, std::memory_order_acq_rel)) {
        svcSleepThread(0);
    }
}

static void resolver_lock_release() {
    std::atomic_store_explicit(&resolver_lock, 0, std::memory_order_release);
}

static void copy_hostname(char destination[SERVER_ADDRESS_TEXT_BYTES], const char *source) {
    u32 index = 0;
    while (source && source[index] && index + 1u < SERVER_ADDRESS_TEXT_BYTES) {
        destination[index] = source[index];
        ++index;
    }
    destination[index] = 0;
}

static void cache_resolved(const char *hostname, const DatagramEndpoint *endpoint) {
    while (std::atomic_flag_test_and_set_explicit(&cache_lock, std::memory_order_acquire)) {
        svcSleepThread(0);
    }
    ServerAddressCacheEntry *entry = &address_cache[address_cache_next++ % SERVER_ADDRESS_CACHE_COUNT];
    entry->used = 0u;

    copy_hostname(entry->hostname, hostname);
    entry->endpoint = *endpoint;

    entry->used = 1u;
    std::atomic_flag_clear_explicit(&cache_lock, std::memory_order_release);
}

static void address_worker(void *) {
    for (;;) {
        for (u32 index = 0; index < SERVER_ADDRESS_CACHE_COUNT; index++) {
            ServerAddressJob *job = &address_jobs[index];
            DatagramEndpoint resolved;
            if (job->state != SERVER_ADDRESS_JOB_PENDING) {
                continue;
            }
            job->state = SERVER_ADDRESS_JOB_RUNNING;

            resolver_lock_acquire();
            if (soc_resolve_hostname(job->hostname, job->port, &resolved)) {
                cache_resolved(job->hostname, &resolved);
                job->state = SERVER_ADDRESS_JOB_EMPTY;
            } else {
                job->state = SERVER_ADDRESS_JOB_FAILED;
            }
            resolver_lock_release();
        }
        svcSleepThread(10000000ll);
    }
}

static int start_address_worker() {
    if (address_worker_handle) {
        return 1;
    }
    return svcCreateThread(&address_worker_handle, address_worker, 0,
                           reinterpret_cast<u32 *>(address_worker_stack + (SERVER_ADDRESS_WORKER_STACK_SIZE /
                                                                           sizeof(address_worker_stack[0]))),
                           0x30, -2) >= 0;
}

static int parse_ipv4(const char *text, u32 *address) {
    u32 value = 0;
    u32 octet = 0;
    int dots = 0;
    int digits = 0;
    const char *at = text;
    if (!text || !address) {
        return 0;
    }
    while (*at) {
        if (*at >= '0' && *at <= '9') {
            octet = octet * 10u + static_cast<u32>(*at - '0');
            if (octet > 255u) {
                return 0;
            }
            digits = 1;
        } else if (*at == '.') {
            if (!digits || dots == 3) {
                return 0;
            }
            value = (value << 8) | octet;
            octet = 0;
            digits = 0;
            ++dots;
        } else {
            return 0;
        }
        ++at;
    }
    if (!digits || dots != 3) {
        return 0;
    }
    *address = (value << 8) | octet;
    return 1;
}

static int parse_hex(char value, u8 *digit) {
    if (value >= '0' && value <= '9') {
        *digit = static_cast<u8>(value - '0');
    } else if (value >= 'a' && value <= 'f') {
        *digit = static_cast<u8>(value - 'a' + 10);
    } else if (value >= 'A' && value <= 'F') {
        *digit = static_cast<u8>(value - 'A' + 10);
    } else {
        return 0;
    }
    return 1;
}

static int parse_ipv6(const char *text, u8 output[16]) {
    u16 groups[8];
    int count = 0;
    int compressed = -1;
    const char *at = text;
    if (!text || !*text || !output) {
        return 0;
    }
    while (*at) {
        u32 value = 0;
        int digits = 0;
        if (*at == ':') {
            if (at[1] != ':' || compressed >= 0) {
                return 0;
            }
            compressed = count;
            at += 2;
            if (!*at) {
                break;
            }
            continue;
        }
        while (*at && *at != ':') {
            u8 digit;
            if (!parse_hex(*at, &digit) || digits == 4) {
                return 0;
            }
            value = (value << 4) | digit;
            ++digits;
            ++at;
        }
        if (!digits || count == 8) {
            return 0;
        }
        groups[count++] = static_cast<u16>(value);
        if (*at == ':') {
            if (at[1] == ':') {
                if (compressed >= 0) {
                    return 0;
                }
                compressed = count;
                at += 2;
                if (!*at) {
                    break;
                }
            } else {
                ++at;
            }
        }
    }
    if (compressed >= 0) {
        int missing = 8 - count;
        if (missing < 1) {
            return 0;
        }
        for (int index = count - 1; index >= compressed; index--) {
            groups[index + missing] = groups[index];
        }
        for (int index = 0; index < missing; index++) {
            groups[compressed + index] = 0;
        }
        count = 8;
    }
    if (count != 8) {
        return 0;
    }
    for (int index = 0; index < 8; index++) {
        output[index * 2] = static_cast<u8>(groups[index] >> 8);
        output[index * 2 + 1] = static_cast<u8>(groups[index]);
    }
    return 1;
}

int server_address_parse(const char *text, u16 port, DatagramEndpoint *endpoint) {
    u8 ipv6[16];
    if (!text || !endpoint || !port) {
        return 0;
    }
    u32 ipv4;
    if (parse_ipv4(text, &ipv4)) {
        datagram_endpoint_ipv4(endpoint, ipv4, port);
        return 1;
    }
    if (parse_ipv6(text, ipv6)) {
        datagram_endpoint_ipv6(endpoint, ipv6, port, 0);
        return 1;
    }
    return 0;
}

static int ascii_alnum(char value) {
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9');
}

int server_address_validate(const char *text) {
    char code[INVITE_CODE_BYTES];
    InviteCodeKind classified = invite_code_parse(text, code);
    if (classified != INVITE_CODE_NOT_CODE) {
        return classified == INVITE_CODE_VALID;
    }
    DatagramEndpoint endpoint;
    u32 index = 0;
    u32 label_length = 0;
    int only_digits_and_dots = 1;
    if (!text || !*text) {
        return 0;
    }
    if (server_address_parse(text, 1, &endpoint)) {
        return 1;
    }
    while (text[index]) {
        char value = text[index];
        if (index + 1u >= SERVER_ADDRESS_TEXT_BYTES) {
            return 0;
        }
        if (value == '.') {
            if (!label_length || text[index - 1u] == '-') {
                return 0;
            }
            label_length = 0;
        } else {
            if (!ascii_alnum(value) && value != '-') {
                return 0;
            }
            if (!label_length && value == '-') {
                return 0;
            }
            if (++label_length > 63u) {
                return 0;
            }
            if (value < '0' || value > '9') {
                only_digits_and_dots = 0;
            }
        }
        ++index;
    }
    if (!label_length || text[index - 1u] == '-') {
        return 0;
    }
    return !only_digits_and_dots;
}

int server_address_lookup_cached(const char *text, u16 port, DatagramEndpoint *endpoint) {
    char code[INVITE_CODE_BYTES];
    if (invite_code_parse(text, code) != INVITE_CODE_NOT_CODE) {
        return 0;
    }
    if (!text || !endpoint || !port) {
        return 0;
    }
    if (server_address_parse(text, port, endpoint)) {
        return 1;
    }
    if (!server_address_validate(text)) {
        return 0;
    }
    if (std::atomic_flag_test_and_set_explicit(&cache_lock, std::memory_order_acquire)) {
        return 0;
    }
    int found = 0;
    for (u32 index = 0; index < SERVER_ADDRESS_CACHE_COUNT; index++) {
        ServerAddressCacheEntry *entry = &address_cache[index];
        if (entry->used && str_case_eq(entry->hostname, text)) {
            *endpoint = entry->endpoint;
            endpoint->port = port;
            found = 1;
            break;
        }
    }
    std::atomic_flag_clear_explicit(&cache_lock, std::memory_order_release);
    return found;
}

int server_address_request(const char *text, u16 port, u32 now_ms, DatagramEndpoint *endpoint) {
    char code[INVITE_CODE_BYTES];
    if (invite_code_parse(text, code) != INVITE_CODE_NOT_CODE) {
        return 0;
    }
    ServerAddressJob *available = nullptr;
    if (server_address_lookup_cached(text, port, endpoint)) {
        return 1;
    }
    if (!endpoint || !port || !server_address_validate(text) || !start_address_worker()) {
        return 0;
    }
    for (u32 index = 0; index < SERVER_ADDRESS_CACHE_COUNT; index++) {
        ServerAddressJob *job = &address_jobs[index];
        if (job->state == SERVER_ADDRESS_JOB_EMPTY) {
            if (!available) {
                available = job;
            }
            continue;
        }
        if (!str_case_eq(job->hostname, text) || job->port != port) {
            continue;
        }
        if (job->state == SERVER_ADDRESS_JOB_FAILED && static_cast<s32>(now_ms - job->retry_at_ms) >= 0) {
            job->retry_at_ms = now_ms + SERVER_ADDRESS_RETRY_MS;

            job->state = SERVER_ADDRESS_JOB_PENDING;
        }
        return 0;
    }
    if (!available) {
        return 0;
    }
    copy_hostname(available->hostname, text);
    available->port = port;
    available->retry_at_ms = now_ms + SERVER_ADDRESS_RETRY_MS;

    available->state = SERVER_ADDRESS_JOB_PENDING;
    return 0;
}

int server_address_resolve(const char *text, u16 port, DatagramEndpoint *endpoint) {
    char code[INVITE_CODE_BYTES];
    if (invite_code_parse(text, code) != INVITE_CODE_NOT_CODE) {
        return 0;
    }
    DatagramEndpoint resolved;
    if (server_address_lookup_cached(text, port, endpoint)) {
        return 1;
    }
    if (!endpoint || !port || !server_address_validate(text)) {
        return 0;
    }
    resolver_lock_acquire();
    int resolved_ok = soc_resolve_hostname(text, port, &resolved);
    if (resolved_ok) {
        cache_resolved(text, &resolved);
    }
    resolver_lock_release();
    if (!resolved_ok) {
        return 0;
    }
    *endpoint = resolved;
    return 1;
}

static void append_char(char *output, u32 capacity, u32 *length, char value) {
    if (*length + 1u < capacity) {
        output[(*length)++] = value;
    }
}

static void append_uint(char *output, u32 capacity, u32 *length, u32 value, int hex) {
    char digits[10];
    u32 count = 0;
    do {
        u32 digit = value % (hex ? 16u : 10u);
        digits[count++] = static_cast<char>(digit < 10u ? '0' + digit : 'a' + digit - 10u);
        value /= hex ? 16u : 10u;
    } while (value && count < sizeof(digits));
    while (count) {
        append_char(output, capacity, length, digits[--count]);
    }
}

int server_address_format(const DatagramEndpoint *endpoint, char *output, u32 capacity, int include_port) {
    u32 length = 0;
    if (!endpoint || !output || capacity < 2u) {
        return 0;
    }
    if (endpoint->family == DATAGRAM_IPV4) {
        for (u32 index = 0; index < 4; index++) {
            append_uint(output, capacity, &length, (endpoint->address_v4 >> (24u - index * 8u)) & 255u, 0);
            if (index != 3u) {
                append_char(output, capacity, &length, '.');
            }
        }
    } else if (endpoint->family == DATAGRAM_IPV6) {
        for (u32 index = 0; index < 8; index++) {
            append_uint(output, capacity, &length,
                        (static_cast<u32>(endpoint->address_v6[index * 2]) << 8) | endpoint->address_v6[index * 2 + 1],
                        1);
            if (index != 7u) {
                append_char(output, capacity, &length, ':');
            }
        }
    } else {
        return 0;
    }
    if (include_port) {
        append_char(output, capacity, &length, ':');
        append_uint(output, capacity, &length, endpoint->port, 0);
    }
    output[length] = 0;
    return 1;
}
