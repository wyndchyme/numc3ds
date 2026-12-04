#ifndef NUMC3DS_NETWORK_DEBUG_H
#define NUMC3DS_NETWORK_DEBUG_H

#include "../core/rt.h"

/* structured logging for the bedrock online module. goes to host debug output (azahar debug log) w/ a
   "NuMC3DS net" prefix, tag and key=value fields, e.g.
   
       NuMC3DS net transport connect type=0x0001 kind=ipv4 addr=192.168.1.7:19132
   
   levels:
       NET_LOG_OFF      nothing
       NET_LOG_INFO     lifecycle only (install, connect, session, errors)
       NET_LOG_VERBOSE  adds per refresh/socket/record stuff */

enum { NET_LOG_OFF = 0, NET_LOG_INFO = 1, NET_LOG_VERBOSE = 2 };

void net_log_set_level(int level);
int net_log_level();
int net_log_enabled(int level);

#define DIAGNOSTIC_IF_ENABLED(level, record) \
    do {                                     \
        if (net_log_enabled(level)) {        \
            record;                          \
        }                                    \
    } while (0)

/* returns 1 after acquiring a record, or 0 when disabled or busy
   write fields and call net_log_close only after a successful open */
int net_log_open(int level, const char *tag, const char *message);
void net_log_hex(const char *key, u32 value);
void net_log_dec(const char *key, u32 value);
void net_log_signed(const char *key, s32 value);
void net_log_flag(const char *key, int value);
void net_log_native_text(const char *key, const void *value);
void net_log_text(const char *key, const char *value);
void net_log_ipv4(const char *key, u32 address_v4, u16 port);
void net_log_bytes(const char *key, const void *data, u32 length);
void net_log_close();

#endif
