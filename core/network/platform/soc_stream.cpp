#include <atomic>
#include <cstddef>
#include <3ds/types.h>
#include <3ds.h>
#include "soc_stream.h"
#include "soc_service.h"
#include "../../util/string_util.h"
#include "../../../diagnostics/network/https_trace.h"

enum { STREAM_TRANSFER_BYTES = 4096 };

static int request(SocStream *stream) {
    Result result = svcSendSyncRequest(stream->service);
    u32 *command = getThreadCommandBuffer();
    int value;
    if (R_FAILED(result)) {
        value = result;
    } else {
        if (R_FAILED(static_cast<Result>(command[1]))) {
            value = static_cast<s32>(command[1]);
        } else {
            value = static_cast<s32>(command[2]);
        }
    }
    if (value < 0) {
        stream->error = value;
    }
    return value;
}

static int pending(SocStream *stream) {
    if (stream->cancel && *stream->cancel) {
        stream->result = SOC_STREAM_CANCELLED;
    } else if (svcGetSystemTick() >= stream->deadline) {
        stream->result = SOC_STREAM_TIMEOUT;
    }
    return stream->result == SOC_STREAM_OK;
}

static int wait_io(SocStream *stream, u32 events) {
    struct {
        s32 socket;
        u32 events;
        u32 ready;
    } descriptor = {stream->socket, events, 0};
    while (pending(stream)) {
        u32 *command = getThreadCommandBuffer();
        u32 *buffers = getThreadStaticBuffers();
        u32 saved[2] = {buffers[0], buffers[1]};
        command[0] = IPC_MakeHeader(0x14, 2, 4);
        command[1] = 1;
        command[2] = 50;
        command[3] = IPC_Desc_CurProcessId();
        command[4] = 0;
        command[5] = IPC_Desc_StaticBuffer(sizeof(descriptor), 10);
        command[6] = reinterpret_cast<u32>(&descriptor);
        buffers[0] = IPC_Desc_StaticBuffer(sizeof(descriptor), 0);
        buffers[1] = reinterpret_cast<u32>(&descriptor);
        int result = request(stream);
        buffers[0] = saved[0];
        buffers[1] = saved[1];
        if (result < 0) {
            stream->result = SOC_STREAM_ERROR;
            return 0;
        }
        if (result > 0 && descriptor.ready) {
            return pending(stream);
        }
    }
    return 0;
}

int soc_stream_open(SocStream *stream, const char *host, u16 port, u64 deadline, const std::atomic<u32> *cancel) {
    zero(stream, sizeof(*stream));
    stream->socket = -1;
    stream->deadline = deadline;
    stream->cancel = cancel;
    u32 service, address;
    if (!soc_service_handle(&service) || !soc_service_resolve_ipv4(host, &address) || !pending(stream)) {
        if (stream->result == SOC_STREAM_OK) {
            stream->result = SOC_STREAM_ERROR;
        }
        return 0;
    }
    stream->service = service;
    u32 *command = getThreadCommandBuffer();
    command[0] = IPC_MakeHeader(2, 3, 2);
    command[1] = 2;
    command[2] = 1;
    command[3] = 0;
    command[4] = IPC_Desc_CurProcessId();
    command[5] = 0;
    int socket = request(stream);
    {
        if (socket < 0) {
            goto failed;
        }
        stream->socket = socket;
        command[0] = IPC_MakeHeader(0x13, 3, 2);
        command[1] = socket;
        command[2] = 4;
        command[3] = 4;
        command[4] = IPC_Desc_CurProcessId();
        command[5] = 0;
        if (request(stream) < 0) {
            goto failed;
        }
        u8 destination[8] = {8,
                             2,
                             static_cast<u8>(port >> 8),
                             static_cast<u8>(port),
                             static_cast<u8>(address >> 24),
                             static_cast<u8>(address >> 16),
                             static_cast<u8>(address >> 8),
                             static_cast<u8>(address)};
        for (;;) {
            if (!pending(stream)) {
                goto failed;
            }
            command = getThreadCommandBuffer();
            command[0] = IPC_MakeHeader(6, 2, 4);
            command[1] = socket;
            command[2] = sizeof(destination);
            command[3] = IPC_Desc_CurProcessId();
            command[4] = 0;
            command[5] = IPC_Desc_StaticBuffer(sizeof(destination), 0);
            command[6] = reinterpret_cast<u32>(destination);
            int result = request(stream);
            if (result == 0 || result == SOC_ALREADY_CONNECTED) {
                stream->error = 0;
                return 1;
            }
            if ((result != SOC_AGAIN && result != SOC_IN_PROGRESS && result != SOC_ALREADY) ||
                !wait_io(stream, SOC_POLLOUT)) {
                goto failed;
            }
        }
    }
failed:
    if (stream->result == SOC_STREAM_OK) {
        stream->result = SOC_STREAM_ERROR;
    }
    diagnostic_https_stream_failure(DIAGNOSTIC_HTTPS_OPEN, stream->socket, stream->result, stream->error);
    soc_stream_close(stream);
    return 0;
}

static int transfer(SocStream *stream, void *bytes, size_t length, bool writing, bool wait) {
    u32 count = length > static_cast<int>(STREAM_TRANSFER_BYTES) ? static_cast<int>(STREAM_TRANSFER_BYTES) : length;
    while (pending(stream)) {
        u32 *command = getThreadCommandBuffer();
        u32 *buffers = getThreadStaticBuffers();
        u32 saved[4] = {buffers[0], buffers[1], buffers[2], buffers[3]};
        command[0] = writing ? IPC_MakeHeader(0xa, 4, 6) : IPC_MakeHeader(8, 4, 2);
        command[1] = stream->socket;
        command[2] = count;
        command[3] = 0;
        command[4] = 0;
        command[5] = IPC_Desc_CurProcessId();
        command[6] = 0;
        if (writing) {
            command[7] = IPC_Desc_StaticBuffer(count, 2);
            command[8] = reinterpret_cast<u32>(bytes);
            command[9] = IPC_Desc_StaticBuffer(0, 1);
            command[10] = 0;
        } else {
            buffers[0] = IPC_Desc_StaticBuffer(count, 0);
            buffers[1] = reinterpret_cast<u32>(bytes);
            buffers[2] = IPC_Desc_StaticBuffer(0, 0);
            buffers[3] = 0;
        }
        int result = request(stream);
        for (u32 index = 0; index < 4; index++) {
            buffers[index] = saved[index];
        }
        if (result >= 0) {
            if (static_cast<u32>(result) > count || (!result && count && wait)) {
                break;
            }
            stream->error = 0;
            return result;
        }
        if (result != SOC_AGAIN) {
            break;
        }
        if (!wait) {
            stream->error = 0;
            return SocStreamWouldBlock;
        }
        if (!wait_io(stream, writing ? SOC_POLLOUT : SOC_POLLIN)) {
            break;
        }
    }
    if (stream->result == SOC_STREAM_OK) {
        stream->result = SOC_STREAM_ERROR;
    }
    diagnostic_https_stream_failure(writing ? DIAGNOSTIC_HTTPS_WRITE : DIAGNOSTIC_HTTPS_READ, stream->socket,
                                    stream->result, stream->error);
    return -1;
}

int soc_stream_read(void *stream, u8 *bytes, size_t length) {
    return transfer(static_cast<SocStream *>(stream), bytes, length, false, true);
}

int soc_stream_try_read(SocStream *stream, u8 *bytes, size_t length) {
    return transfer(stream, bytes, length, false, false);
}

int soc_stream_write(void *stream, const u8 *bytes, size_t length) {
    return transfer(static_cast<SocStream *>(stream), const_cast<u8 *>(bytes), length, true, true);
}

void soc_stream_close(SocStream *stream) {
    if (stream->socket >= 0) {
        s32 saved_error = stream->error;
        u32 *command = getThreadCommandBuffer();
        command[0] = IPC_MakeHeader(0xb, 1, 2);
        command[1] = stream->socket;
        command[2] = IPC_Desc_CurProcessId();
        command[3] = 0;
        request(stream);
        stream->socket = -1;
        stream->error = saved_error;
    }
}
