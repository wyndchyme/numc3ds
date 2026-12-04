#include <atomic>
#ifndef NUMC3DS_SOC_STREAM_H
#define NUMC3DS_SOC_STREAM_H

#include <3ds/types.h>
#include <stddef.h>

enum SocStreamResult { SOC_STREAM_OK, SOC_STREAM_ERROR, SOC_STREAM_TIMEOUT, SOC_STREAM_CANCELLED };
inline constexpr int SocStreamWouldBlock = -2;
struct SocStream {
    u32 service;
    s32 socket;
    s32 error;
    SocStreamResult result;
    u64 deadline;
    const std::atomic<u32> *cancel;
};

int soc_stream_open(SocStream *stream, const char *host, u16 port, u64 deadline, const std::atomic<u32> *cancel);
int soc_stream_read(void *stream, u8 *bytes, size_t length);
int soc_stream_try_read(SocStream *stream, u8 *bytes, size_t length);
int soc_stream_write(void *stream, const u8 *bytes, size_t length);
void soc_stream_close(SocStream *stream);

#endif
