#include <atomic>
#include "sd_logger.h"
#include "platform/sd_writer.h"
#include "../core/state.h"
#include "../core/runtime/thread_identity.h"
#include "../core/runtime/sdk_thread.h"
#include "../core/util/string_util.h"
#include "../core/world_transfer/world_transfer_fs.h"

enum { CAPACITY = 16384, STACK_BYTES = 16384, WRITE_THRESHOLD = 4096, WRITE_INTERVAL_MS = 2000 };
// share core 2 fairly with the mesh worker. sdk_thread_start selects the caller's priority on Old 3DS
constexpr int writer_priority = 0x2D;
static const char log_path[] = "sdmc:/numc3ds_log.txt";
static const char previous_path[] = "sdmc:/numc3ds_log.previous.txt";
static const char flag_path[] = "sdmc:/numc3ds_debug.txt";
static const char header[] = "=== NuMC3DS trace build " __DATE__ " " __TIME__ " ===\n";
struct LogWriter {
    char pending[CAPACITY], draining[CAPACITY];
};
enum class FileStatus { Starting, Ready, Failed };
constinit static LogWriter *writer{};
constinit static SdkThread writer_thread{};
constinit static std::atomic_flag lock{};
constinit static std::atomic<u32> pending_size{};
constinit static std::atomic<u32> draining_size{};
constinit static std::atomic<u32> dropped{};
constinit static std::atomic<u32> flag_dirty{};
constinit static std::atomic<void *> writing_tls{};
constinit static unsigned long long file_offset{};
constinit static std::atomic<int> enabled{};
constinit static std::atomic<unsigned> generation{};
constinit static int initialized{}, file_created{};
constinit static WtFsFile output_file{};
constinit static std::atomic<u32> flush_requested{};
constinit static std::atomic<FileStatus> file_status{FileStatus::Starting};
constinit static const char *failure_operation{};
constinit static s32 failure_result{};
static void (*original_output)(const char *, u32);

static int acquire() {
    return !std::atomic_flag_test_and_set_explicit(&lock, std::memory_order_acquire);
}
int sd_logger_busy() {
    void *writing_thread = writing_tls.load(std::memory_order_acquire);
    return writing_thread && writing_thread == runtime_thread_identity();
}
unsigned sd_logger_generation() {
    return std::atomic_load_explicit(&generation, std::memory_order_acquire);
}
int sd_logger_enabled() {
    return enabled.load(std::memory_order_acquire);
}

static void fail(const char *operation, s32 result = 0) {
    enabled.store(0, std::memory_order_release);
    generation.fetch_add(1, std::memory_order_release);
    failure_operation = operation;
    failure_result = result;
    file_status.store(FileStatus::Failed, std::memory_order_release);
    wt_fs_close_file(&output_file);
    while (!acquire()) {
        sd_writer_sleep(1000000LL);
    }
    pending_size.store(0);
    draining_size.store(0);
    flush_requested.store(0);
    std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
}

static void write_file() {
    u32 written = 0;
    if (!wt_fs_mount_sdmc()) {
        fail("mount SD card");
        return;
    }
    if (!file_created) {
        int is_dir;
        if (wt_fs_exists(log_path, &is_dir)) {
            if ((wt_fs_exists(previous_path, &is_dir) && !wt_fs_delete_file(previous_path)) ||
                !wt_fs_rename(log_path, previous_path)) {
                fail("preserve previous log");
                return;
            }
        }
        if (!wt_fs_create_file(log_path, 0)) {
            fail("create SD:/numc3ds_log.txt");
            return;
        }
        file_created = 1;
    }
    s32 result = 0;
    if (!output_file.handle && !wt_fs_open_file_result(log_path, 1, &output_file, &result)) {
        fail("open SD:/numc3ds_log.txt", result);
        return;
    }
    if (wt_fs_write_result(&output_file, static_cast<long long>(file_offset), writer->draining,
                           draining_size.load(std::memory_order_seq_cst), &written, &result) &&
        written && written <= draining_size.load(std::memory_order_seq_cst)) {
        file_offset += written;
        for (u32 i = written; i < draining_size.load(std::memory_order_seq_cst); i++) {
            writer->draining[i - written] = writer->draining[i];
        }
        draining_size.fetch_sub(written, std::memory_order_seq_cst);
        if (!draining_size.load()) {
            file_status.store(FileStatus::Ready, std::memory_order_release);
        }
    } else {
        fail("write SD:/numc3ds_log.txt", result);
    }
}

static void run(void *) {
    u32 last_write = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    for (;;) {
        if (!enabled.load(std::memory_order_seq_cst) && !pending_size.load(std::memory_order_seq_cst) &&
            !draining_size.load(std::memory_order_seq_cst) && !flag_dirty.load(std::memory_order_seq_cst)) {
            writing_tls.store(nullptr, std::memory_order_seq_cst);
            if (!sd_writer_signal_wait()) {
                fail("wait for SD writer");
                return;
            }
            continue;
        }
        writing_tls.store(runtime_thread_identity(), std::memory_order_seq_cst);
        if (std::atomic_exchange_explicit(&flag_dirty, 0, std::memory_order_acquire)) {
            int is_dir;
            const bool active = enabled.load(std::memory_order_seq_cst) != 0;
            if (!wt_fs_mount_sdmc()) {
                fail("mount SD card");
            } else if (active && !wt_fs_exists(flag_path, &is_dir) && !wt_fs_create_file(flag_path, 0)) {
                fail("save SD logging preference");
            } else if (!active && wt_fs_exists(flag_path, &is_dir) && !wt_fs_delete_file(flag_path)) {
                fail("remove SD logging preference");
            }
        }
        u32 now = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
        int due = flush_requested.load(std::memory_order_seq_cst) || !enabled.load(std::memory_order_seq_cst) ||
                  pending_size.load(std::memory_order_seq_cst) >= WRITE_THRESHOLD ||
                  static_cast<u32>(now - last_write) >= WRITE_INTERVAL_MS;
        if (!draining_size.load(std::memory_order_seq_cst) && due && acquire()) {
            std::atomic_exchange_explicit(&flush_requested, 0, std::memory_order_acquire);
            draining_size.store(pending_size.load(), std::memory_order_seq_cst);
            cp(writer->draining, writer->pending, pending_size.load(std::memory_order_seq_cst));
            pending_size.store(0, std::memory_order_seq_cst);
            if (dropped.load(std::memory_order_seq_cst)) {
                static const char lost[] = "NuMC3DS logger: SD records omitted (buffer full or lock unavailable)\n";
                if (draining_size.load(std::memory_order_seq_cst) + sizeof(lost) <= CAPACITY) {
                    cp(writer->draining + draining_size.load(std::memory_order_seq_cst), lost, sizeof(lost) - 1);
                    draining_size.fetch_add(sizeof(lost) - 1, std::memory_order_seq_cst);
                    dropped.store(0, std::memory_order_seq_cst);
                }
            }
            std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
        }
        if (draining_size.load(std::memory_order_seq_cst)) {
            write_file();
            last_write = now;
        }
        if (!enabled.load(std::memory_order_seq_cst) && !pending_size.load(std::memory_order_seq_cst) &&
            !draining_size.load(std::memory_order_seq_cst)) {
            wt_fs_close_file(&output_file);
        }
        writing_tls.store(nullptr, std::memory_order_seq_cst);
        sd_writer_sleep(100000000LL);
    }
}
/* only the dedicated SDK thread does file I/O and uses TLS, callers only copy bounded records, so filesystem
   failures can't recursively log into their own queue */
static void output(const char *data, u32 length) {
    u32 count = 0;
    if (!enabled.load(std::memory_order_seq_cst) || !data) {
        return;
    }
    while (count < length && data[count]) {
        count++;
    }
    if (original_output && count) {
        original_output(data, count);
    }
    if (!writer || !count || sd_logger_busy()) {
        return;
    }
    if (!acquire()) {
        std::atomic_fetch_add(&dropped, 1);
        return;
    }
    if (!enabled.load(std::memory_order_acquire)) {
        std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
        return;
    }
    if (count <= CAPACITY - pending_size.load(std::memory_order_seq_cst)) {
        cp(writer->pending + pending_size.load(std::memory_order_seq_cst), data, count);
        pending_size.fetch_add(count, std::memory_order_seq_cst);
    } else {
        dropped.fetch_add(1, std::memory_order_seq_cst);
    }
    std::atomic_flag_clear_explicit(&lock, std::memory_order_release);
}

void sd_logger_request_flush() {
    if (!enabled.load(std::memory_order_seq_cst) || !writer || sd_logger_busy()) {
        return;
    }
    flush_requested.store(1, std::memory_order_seq_cst);
    sd_writer_signal_wake();
}

void sd_logger_flush() {
    if (!enabled.load(std::memory_order_seq_cst) || !writer || sd_logger_busy()) {
        return;
    }
    sd_logger_request_flush();
    u32 started = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    while (pending_size.load(std::memory_order_seq_cst) || draining_size.load(std::memory_order_seq_cst) ||
           flag_dirty.load(std::memory_order_seq_cst)) {
        if (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - started >= 500) {
            break;
        }
        sd_writer_sleep(1000000LL);
    }
}

void sd_logger_set_enabled(int value) {
    if (value && enabled.load(std::memory_order_acquire)) {
        return;
    }
    if (value) {
        file_status.store(FileStatus::Starting, std::memory_order_release);
    }
    if (value && !writer) {
        writer = static_cast<LogWriter *>(s->host.heap_alloc(sizeof(*writer)));
        if (!writer) {
            fail("allocate SD writer");
            return;
        }
        if (!sd_writer_signal_create()) {
            s->host.heap_free(writer);
            writer = nullptr;
            fail("create SD writer signal");
            return;
        }
        if (!sdk_thread_start(&writer_thread, &s->host, run, nullptr, STACK_BYTES, writer_priority,
                              SDK_THREAD_BACKGROUND_CORE)) {
            sd_writer_signal_close();
            s->host.heap_free(writer);
            writer = nullptr;
            fail("create SD writer thread");
            static const char failed[] = "NuMC3DS SD logger: writer creation failed\n";
            if (original_output) {
                original_output(failed, sizeof(failed) - 1);
            }
            return;
        }
    }
    int was_enabled = enabled.load(std::memory_order_seq_cst);
    if (was_enabled != (value != 0)) {
        std::atomic_fetch_add_explicit(&generation, 1, std::memory_order_release);
    }
    enabled.store(value != 0, std::memory_order_seq_cst);
    flag_dirty.store(1, std::memory_order_seq_cst);
    if (writer) {
        sd_writer_signal_wake();
    }
    if (enabled.load(std::memory_order_seq_cst) && !was_enabled) {
        output(header, sizeof(header) - 1);
        sd_logger_request_flush();
    }
}

void sd_logger_status_text(char *text, unsigned capacity) {
    u32 start = reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)();
    while (enabled.load(std::memory_order_acquire) &&
           file_status.load(std::memory_order_acquire) == FileStatus::Starting &&
           reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - start < 1500) {
        sd_writer_sleep(1000000LL);
    }
    unsigned length = 0;
    if (file_status.load(std::memory_order_acquire) == FileStatus::Failed) {
        append(text, capacity, &length, "Could not ");
        append(text, capacity, &length, failure_operation);
        if (failure_result) {
            append(text, capacity, &length, ". FS result: ");
            append_int(text, capacity, &length, failure_result);
        }
    } else {
        append(text, capacity, &length,
               file_status.load(std::memory_order_acquire) == FileStatus::Ready
                   ? "Saving logs to SD:/numc3ds_log.txt."
                   : "SD logging is starting. Log path: SD:/numc3ds_log.txt.");
    }
}

void sd_logger_init() {
    if (initialized || !s || s == reinterpret_cast<State *>(0xFFFFFFFFu)) {
        return;
    }
    initialized = 1;
    original_output = s->host.debug_string;
    s->host.debug_string = output;
    int is_dir;
    if (wt_fs_mount_sdmc() && wt_fs_exists(flag_path, &is_dir) && !is_dir) {
        sd_logger_set_enabled(1);
    }
}
