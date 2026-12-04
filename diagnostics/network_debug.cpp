#include "runtime/atomic_transition.h"
#include <atomic>
#include "../core/runtime/thread_identity.h"
#include "../core/commands/native_types.h"
#include "progress_trace.h"
#include "../core/seams.h"
#include "network_debug.h"
#include "../core/state.h"
#include "sd_logger.h"

enum {
    NET_LOG_BUFFER_BYTES = 256,
    NET_LOG_HEX_BYTES = 256,
};

constinit static char net_log_buffer[NET_LOG_BUFFER_BYTES]{};
constinit static u32 net_log_length{};
static int net_log_active_level = NET_LOG_OFF;
constinit static int net_log_line_open{};
constinit static std::atomic<void *> net_log_owner{};

static void net_log_put(const char *text, u32 length) {
    if (!text) {
        return;
    }
    for (u32 index = 0; index < length && net_log_length + 1u < NET_LOG_BUFFER_BYTES; index++) {
        net_log_buffer[net_log_length++] = text[index];
    }
}

static void net_log_put_cstr(const char *text) {
    u32 length = 0;
    if (!text) {
        return;
    }
    while (text[length] && net_log_length + length + 1u < NET_LOG_BUFFER_BYTES) {
        ++length;
    }
    net_log_put(text, length);
}

static void net_log_put_dec(u32 value) {
    char digits[11];
    u32 count = 0;
    do {
        digits[count++] = static_cast<char>('0' + (value % 10u));
        value /= 10u;
    } while (value);
    while (count) {
        net_log_put(&digits[--count], 1u);
    }
}

static void net_log_put_hex8(u32 value) {
    static const char digits[] = "0123456789ABCDEF";
    char out[8];
    for (int index = 7; index >= 0; index--) {
        out[index] = digits[value & 15u];
        value >>= 4;
    }
    net_log_put(out, 8u);
}

static void net_log_put_hex2(u8 value) {
    static const char digits[] = "0123456789ABCDEF";
    char out[2];
    out[0] = digits[(value >> 4) & 15u];
    out[1] = digits[value & 15u];
    net_log_put(out, 2u);
}

static void net_log_key(const char *key) {
    net_log_put(" ", 1u);
    net_log_put_cstr(key ? key : "?");
    net_log_put("=", 1u);
}

void net_log_set_level(int level) {
    if (level < NET_LOG_OFF) {
        level = NET_LOG_OFF;
    }
    if (level > NET_LOG_VERBOSE) {
        level = NET_LOG_VERBOSE;
    }
    net_log_active_level = level;
}

int net_log_level() {
    return sd_logger_enabled() ? net_log_active_level : NET_LOG_OFF;
}

int net_log_enabled(int level) {
    return sd_logger_enabled() && net_log_active_level >= level;
}

int net_log_open(int level, const char *tag, const char *message) {
    if (!net_log_enabled(level)) {
        return 0;
    }
    if (!numc3ds::try_transition(net_log_owner, nullptr, runtime_thread_identity())) {
        return 0;
    }
    net_log_line_open = 0;
    if (!net_log_enabled(level)) {
        std::atomic_store_explicit(&net_log_owner, nullptr, std::memory_order_release);
        return 0;
    }
    net_log_length = 0;
    net_log_put_cstr("NuMC3DS net ms=");
    net_log_put_dec(reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)());
    net_log_put(" ", 1u);
    net_log_put_cstr(tag ? tag : "?");
    if (message) {
        net_log_put(" ", 1u);
        net_log_put_cstr(message);
    }
    net_log_line_open = 1;
    return 1;
}

void net_log_hex(const char *key, u32 value) {
    if (!net_log_line_open || net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    net_log_key(key);
    net_log_put("0x", 2u);
    net_log_put_hex8(value);
}

void net_log_dec(const char *key, u32 value) {
    if (!net_log_line_open || net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    net_log_key(key);
    net_log_put_dec(value);
}

void net_log_signed(const char *key, s32 value) {
    if (!net_log_line_open || net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    net_log_key(key);
    if (value < 0) {
        net_log_put("-", 1u);
        net_log_put_dec(static_cast<u32>(-(value + 1)) + 1u);
    } else {
        net_log_put_dec(static_cast<u32>(value));
    }
}

void net_log_flag(const char *key, int value) {
    if (!net_log_line_open || net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    net_log_key(key);
    net_log_put(value ? "true" : "false", value ? 4u : 5u);
}

void net_log_text(const char *key, const char *value) {
    if (!net_log_line_open || net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    net_log_key(key);
    net_log_put_cstr(value ? value : "");
}

void net_log_ipv4(const char *key, u32 address_v4, u16 port) {
    if (!net_log_line_open || net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    net_log_key(key);
    net_log_put_dec((address_v4 >> 24) & 0xffu);
    net_log_put(".", 1u);
    net_log_put_dec((address_v4 >> 16) & 0xffu);
    net_log_put(".", 1u);
    net_log_put_dec((address_v4 >> 8) & 0xffu);
    net_log_put(".", 1u);
    net_log_put_dec(address_v4 & 0xffu);
    net_log_put(":", 1u);
    net_log_put_dec(port);
}

void net_log_bytes(const char *key, const void *data, u32 length) {
    const u8 *bytes = static_cast<const u8 *>(data);
    if (!net_log_line_open || net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    net_log_key(key);
    if (!bytes) {
        net_log_put("<null>", 6u);
        return;
    }
    u32 capped = length < static_cast<int>(NET_LOG_HEX_BYTES) ? length : static_cast<int>(NET_LOG_HEX_BYTES);
    for (u32 index = 0; index < capped; index++) {
        net_log_put_hex2(bytes[index]);
    }
    if (capped < length) {
        net_log_put("..", 2u);
    }
}

void net_log_close() {
    if (net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    if (net_log_line_open) {
        if (net_log_length + 1u < NET_LOG_BUFFER_BYTES) {
            net_log_put("\n", 1u);
        } else {
            net_log_buffer[net_log_length - 1u] = '\n';
        }
        if (s && s->host.debug_string) {
            s->host.debug_string(net_log_buffer, net_log_length);
        }
        net_log_line_open = 0;
    }
    std::atomic_store_explicit(&net_log_owner, nullptr, std::memory_order_release);
}

void net_log_native_text(const char *key, const void *value) {
    if (!net_log_line_open || net_log_owner.load(std::memory_order_seq_cst) != runtime_thread_identity()) {
        return;
    }
    const NativeGstdString *str = static_cast<const NativeGstdString *>(value);
    if (str && str->handle) {
        u32 len = *reinterpret_cast<const u32 *>(str->handle - 4u);
        char buf[68];
        if (len > 64u) {
            len = 64u;
        }
        cp(buf, reinterpret_cast<const void *>(str->handle), len);
        buf[len] = 0;
        net_log_text(key, buf);
    } else {
        net_log_text(key, "<null>");
    }
}
