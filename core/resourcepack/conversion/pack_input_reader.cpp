#include <memory>
#include <atomic>
#include <3ds.h>
#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_input_reader.h"
#include "pack_input_cache.h"
#include "pack_input_file.h"
#include "../pack_work.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

enum { INPUT_READERS = 16, INPUT_READ_BYTES = 32768, INPUT_STACK_BYTES = 8192 };

enum { INPUT_READING, INPUT_READY, INPUT_LAST, INPUT_FAILED };

constinit static std::atomic<u32> active_readers{};

static u32 reserve_readers() {
    u32 requested = INPUT_READERS / pack_work_parallelism();
    u32 active = std::atomic_load(&active_readers);
    u32 count;
    do {
        count = INPUT_READERS - active;
        if (count > requested) {
            count = requested;
        }
        if (!count) {
            return 0;
        }
    } while (!std::atomic_compare_exchange_weak(&active_readers, &active, active + count));
    return count;
}

struct InputReaders;
struct InputThreadFunction {
    void (*destroy)(void *);
    void (*invoke)(void (*)(u32), const void *);
    void (*entry)(u32);
    void *context, *auto_stack;
};
struct InputReader {
    InputThreadFunction function;
    InputReaders *owner;
    const NativeInput *input;
    std::atomic<u32> state;
    u32 count, length;
    char filename[WT_FS_MAX_PATH];
    u32 handle;
    u32 ready[2], available[2];
    PackInputChecksums checksums;
    u8 bytes[INPUT_READ_BYTES];
    u64 stack[INPUT_STACK_BYTES / sizeof(u64)];
};

struct InputReaders {
    std::atomic<u32> stop;
    std::atomic<u32> count;
    u32 checksum_flags;
    const PackInputVisitor *visitor;
    void *context;
    InputReader reader[];
};

static void input_event_initialize(u32 event[2]) {
    reinterpret_cast<void (*)(void *, int)>(SEAM_nn_os_LightEvent_Initialize)(event, 0);
}
static void input_event_signal(u32 event[2]) {
    reinterpret_cast<void (*)(void *)>(SEAM_nn_os_LightEvent_Signal)(event);
}
static void input_event_wait(u32 event[2]) {
    reinterpret_cast<void (*)(void *)>(SEAM_nn_os_LightEvent_Wait)(event);
}

static void input_reader_publish(InputReader *reader, u32 state) {
    std::atomic_store_explicit(&reader->state, state, std::memory_order_release);
}

static void input_reader_run(u32 argument) {
    InputReader *reader = reinterpret_cast<InputReader *>(argument);
    input_event_wait(reader->available);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    for (const NativeInput *input = reader->input; input && !reader->owner->stop;) {
        PackInputFile file = {};
        u32 offset = 0;
        pack_input_checksums_begin(&reader->checksums, reader->owner->checksum_flags);
        reader->length = input->bytes;
        {
            if (reader->owner->visitor->resolve) {
                if (!reader->owner->visitor->resolve(reader->owner->context, input, reader->filename,
                                                     sizeof(reader->filename), &reader->length, &file)) {
                    goto failure;
                }
            } else if (!wt_fs_copy_text(reader->filename, sizeof(reader->filename), input->path)) {
                goto failure;
            }
            const u8 *cached = pack_input_cache_find(reader->filename, reader->length);
            if (!cached && file.kind == PACK_INPUT_CLOSED && !pack_input_file_open(reader->filename, &file)) {
                goto failure;
            }
            do {
                if (reader->owner->stop) {
                    break;
                }
                u32 count = reader->length - offset;
                if (count > INPUT_READ_BYTES) {
                    count = INPUT_READ_BYTES;
                }
                u32 read = 0;
                if (cached) {
                    cp(reader->bytes, cached + offset, count);
                    read = count;
                } else if (count &&
                           (!pack_input_file_read(&file, offset, reader->bytes, count, &read) || read != count)) {
                    goto failure;
                }
                offset += read;
                if (reader->owner->checksum_flags) {
                    pack_input_checksums_update(&reader->checksums, reader->bytes, read);
                }
                reader->count = read;
                if (offset == reader->length) {
                    pack_input_file_close(&file);
                    if (reader->owner->checksum_flags) {
                        pack_input_checksums_finish(&reader->checksums);
                    }
                }
                input_reader_publish(reader, offset == reader->length ? INPUT_LAST : INPUT_READY);
                input_event_signal(reader->ready);
                input_event_wait(reader->available);
                std::atomic_thread_fence(std::memory_order_seq_cst);
            } while (offset < reader->length);
            pack_input_file_close(&file);
            for (u32 index = 0; index < reader->owner->count && input; index++) {
                input = input->next;
            }
            continue;
        }
    failure:
        pack_input_file_close(&file);
        input_reader_publish(reader, INPUT_FAILED);
        input_event_signal(reader->ready);
        break;
    }
    return;
}

static void input_reader_invoke(void (*entry)(u32), const void *context) {
    entry(reinterpret_cast<u32>(context));
}
static void input_reader_destroy(void *) {
}

static int read_serial(const NativeInput *inputs, const PackInputVisitor *visitor, void *context, u8 *buffer) {
    for (const NativeInput *input = inputs; input; input = input->next) {
        u32 storage[(sizeof(NativeInput) + WT_FS_MAX_PATH + 3) / 4];
        NativeInput *view = static_cast<NativeInput *>(static_cast<void *>(storage));
        char filename[WT_FS_MAX_PATH];
        const NativeInput *current = input;
        PackInputFile file = {};
        if (visitor->resolve) {
            cp(view, input, sizeof(*input));
            if (!wt_fs_copy_text(view->path, WT_FS_MAX_PATH, input->path) ||
                !visitor->resolve(context, input, filename, sizeof(filename), &view->bytes, &file)) {
                pack_input_file_close(&file);
                return 0;
            }
            current = view;
        } else if (!wt_fs_copy_text(filename, sizeof(filename), input->path)) {
            return 0;
        }

        PackInputChecksums checksums;
        pack_input_checksums_begin(&checksums, visitor->checksum_flags);
        if (visitor->begin && !visitor->begin(context, current)) {
            pack_input_file_close(&file);
            return 0;
        }
        const u8 *cached = pack_input_cache_find(filename, current->bytes);
        if (!cached && file.kind == PACK_INPUT_CLOSED && !pack_input_file_open(filename, &file)) {
            return 0;
        }
        u32 offset = 0;
        int valid = 1;
        while (offset < current->bytes) {
            u32 read;
            u32 count = current->bytes - offset;
            if (count > INPUT_READ_BYTES) {
                count = INPUT_READ_BYTES;
            }
            if (cached) {
                cp(buffer, cached + offset, count);
                read = count;
            } else if (!pack_input_file_read(&file, offset, buffer, count, &read) || read != count) {
                valid = 0;
                break;
            }
            if (visitor->checksum_flags) {
                pack_input_checksums_update(&checksums, buffer, read);
            }
            if (!visitor->data(context, current, buffer, read)) {
                valid = 0;
                break;
            }
            offset += read;
            if (offset == current->bytes && current->bytes <= INPUT_READ_BYTES) {
                pack_input_cache_store(filename, buffer, current->bytes);
            }
        }
        pack_input_file_close(&file);
        if (valid && visitor->checksum_flags) {
            pack_input_checksums_finish(&checksums);
            if (visitor->checksums) {
                valid = visitor->checksums(context, current, checksums.digest, checksums.crc);
            }
        }
        if (!valid || (visitor->end && !visitor->end(context, current))) {
            return 0;
        }
    }
    return 1;
}

int pack_input_read(const NativeInput *inputs, const PackInputVisitor *visitor, void *context) {
    if (!inputs) {
        return 1;
    }
    /* concurrent file pipelines share one helper-thread budget */
    u32 reserved = reserve_readers();
    u32 capacity = reserved;
    InputReaders *readers = nullptr;
    while (capacity && !readers) {
        readers = static_cast<InputReaders *>(s->host.heap_alloc(sizeof(*readers) + capacity * sizeof(InputReader)));
        if (!readers) {
            capacity /= 2;
        }
    }
    std::atomic_fetch_sub(&active_readers, reserved - capacity);
    if (!readers) {
        u8 *buffer = static_cast<u8 *>(s->host.heap_alloc(INPUT_READ_BYTES));
        if (!buffer) {
            return 0;
        }
        int success = read_serial(inputs, visitor, context, buffer);
        s->host.heap_free(buffer);
        return success;
    }
    std::construct_at(readers);
    readers->checksum_flags = visitor->checksum_flags;
    readers->visitor = visitor;
    readers->context = context;
    for (u32 index = 0; index < capacity; index++) {
        InputReader *reader = std::construct_at(&readers->reader[index]);
        reader->owner = readers;
        reader->input = nullptr;
        reader->state = INPUT_READING;
        reader->count = reader->handle = 0;
        input_event_initialize(reader->ready);
        input_event_initialize(reader->available);
    }
    using CreateThreadFn = s32 (*)(u32 *, void (*)(u32), u32, void *, s32, s32);
    const NativeInput *input = inputs;
    u32 started = 0;
    int success = 1;
    for (; started < capacity && input; started++, input = input->next) {
        InputReader *reader = &readers->reader[started];
        reader->owner = readers;
        reader->input = input;
        reader->state = INPUT_READING;
        reader->function =
            (InputThreadFunction){input_reader_destroy, input_reader_invoke, input_reader_run, reader, nullptr};
        std::atomic_thread_fence(std::memory_order_seq_cst);
        if (reinterpret_cast<CreateThreadFn>(SEAM_gsvc_CreateThread)(
                &reader->handle, reinterpret_cast<void (*)(u32)>(SEAM_nn_os_Thread_ThreadStart),
                reinterpret_cast<u32>(&reader->function), reader->stack + INPUT_STACK_BYTES / sizeof(u64), 0x30,
                0) < 0) {
            break;
        }
    }
    std::atomic_fetch_sub(&active_readers, capacity - started);
    std::atomic_thread_fence(std::memory_order_seq_cst);
    readers->count = started;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_input_reader_input_readers(started, active_readers));
    for (u32 i = 0; i < started; i++) {
        input_event_signal(readers->reader[i].available);
    }
    int created = started != 0;
    if (created) {
        u32 index = 0;
        for (input = inputs; input && success; input = input->next, index++) {
            InputReader *reader = &readers->reader[index % started];
            u32 storage[(sizeof(NativeInput) + WT_FS_MAX_PATH + 3) / 4];
            NativeInput *view = static_cast<NativeInput *>(static_cast<void *>(storage));
            const NativeInput *current = input;
            if (!visitor->resolve && visitor->begin && !visitor->begin(context, input)) {
                success = 0;
                break;
            }
            u32 offset = 0;
            do {
                input_event_wait(reader->ready);
                std::atomic_thread_fence(std::memory_order_seq_cst);
                u32 state = reader->state;
                if (state != INPUT_READY && state != INPUT_LAST) {
                    success = 0;
                    break;
                }
                if (!offset && visitor->resolve) {
                    cp(view, input, sizeof(*input));
                    view->bytes = reader->length;
                    if (!wt_fs_copy_text(view->path, WT_FS_MAX_PATH, input->path)) {
                        success = 0;
                        break;
                    }
                    current = view;
                    if (visitor->begin && !visitor->begin(context, current)) {
                        success = 0;
                        break;
                    }
                }
                if ((!reader->count && current->bytes) || reader->count > current->bytes - offset ||
                    (state == INPUT_LAST) != (reader->count == current->bytes - offset)) {
                    success = 0;
                    break;
                }
                if (!visitor->data(context, current, reader->bytes, reader->count)) {
                    success = 0;
                    break;
                }
                offset += reader->count;
                if (state == INPUT_LAST && current->bytes <= INPUT_READ_BYTES) {
                    pack_input_cache_store(reader->filename, reader->bytes, current->bytes);
                }
                if (state == INPUT_LAST && visitor->checksum_flags && visitor->checksums &&
                    !visitor->checksums(context, current, reader->checksums.digest, reader->checksums.crc)) {
                    success = 0;
                    break;
                }
                input_reader_publish(reader, INPUT_READING);
                input_event_signal(reader->available);
            } while (offset < current->bytes);
            if (success && visitor->end) {
                success = visitor->end(context, current);
            }
        }
    }
    readers->stop = 1;
    std::atomic_thread_fence(std::memory_order_seq_cst);
    for (u32 i = 0; i < started; i++) {
        input_event_signal(readers->reader[i].available);
    }
    for (u32 index = 0; index < started; index++) {
        InputReader *reader = &readers->reader[index];
        /* Handles are joined before their stacks are freed */
        while (R_FAILED(svcWaitSynchronization(reader->handle, -1LL))) {
            svcSleepThread(1000000LL);
        }
        svcCloseHandle(reader->handle);
    }
    std::atomic_fetch_sub(&active_readers, started);
    if (!created) {
        success = read_serial(inputs, visitor, context, readers->reader[0].bytes);
    }
    for (u32 index = 0; index < capacity; ++index) {
        std::destroy_at(&readers->reader[index]);
    }
    std::destroy_at(readers);
    s->host.heap_free(readers);
    return success;
}
