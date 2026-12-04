#include "../../../diagnostics/network/discovery_trace.h"
#include "server_repository.h"
#include "../invites/invite_code.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"

static constexpr char SERVER_FILE[] = "sdmc:/Minecraft 3DS/servers.dat";

constinit static ServerEntry *saved_entries{};
constinit static u32 saved_count{};
constinit static u32 saved_capacity{};
constinit static int loaded{};

static int copy_field(char *output, u32 capacity, const char *start, u32 length) {
    if (!output || !capacity || !start || length >= capacity) {
        return 0;
    }
    for (u32 i = 0; i < length; i++) {
        if (start[i] == '\t' || start[i] == '\r' || start[i] == '\n') {
            return 0;
        }
        output[i] = start[i];
    }
    output[length] = 0;
    return 1;
}
static int reserve(u32 required) {
    if (required <= saved_capacity) {
        return 1;
    }
    if (!s || !s->host.heap_alloc || !s->host.heap_free) {
        return 0;
    }
    u32 capacity = saved_capacity ? saved_capacity * 2u : 8u;
    while (capacity < required) {
        capacity *= 2u;
    }
    ServerEntry *next = static_cast<ServerEntry *>(s->host.heap_alloc(capacity * sizeof(*next)));
    if (!next) {
        return 0;
    }
    zero(next, capacity * sizeof(*next));
    for (u32 i = 0; i < saved_count; i++) {
        next[i] = saved_entries[i];
    }
    if (saved_entries) {
        s->host.heap_free(saved_entries);
    }
    saved_entries = next;
    saved_capacity = capacity;
    return 1;
}
static int parse_port(const char *text, u32 length, u16 *port) {
    u32 value = 0;
    if (!text || !length || !port) {
        return 0;
    }
    for (u32 i = 0; i < length; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return 0;
        }
        value = value * 10u + static_cast<u32>(text[i] - '0');
        if (value > 65535u) {
            return 0;
        }
    }
    if (!value) {
        return 0;
    }
    *port = static_cast<u16>(value);
    return 1;
}
static int append_loaded(const char *name, u32 name_length, const char *address, u32 address_length, const char *port,
                         u32 port_length) {
    if (!reserve(saved_count + 1u)) {
        return 0;
    }
    ServerEntry *entry = &saved_entries[saved_count];
    zero(entry, sizeof(*entry));
    if (!copy_field(entry->name, sizeof(entry->name), name, name_length) ||
        !copy_field(entry->address, sizeof(entry->address), address, address_length) ||
        !parse_port(port, port_length, &entry->port) || !server_address_validate(entry->address) ||
        invite_code_parse(entry->address, nullptr) != INVITE_CODE_NOT_CODE) {
        return 0;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_server_repository_loaded(saved_count, entry->name, entry->address, entry->port));
    saved_count++;
    return 1;
}
static int persist() {
    WtFsFile file;
    u32 size = 0;
    u32 written = 0;
    u32 at = 0;
    if (!wt_fs_ensure_public_roots()) {
        return 0;
    }
    u32 i;
    for (i = 0; i < saved_count; i++) {
        size += text_len(saved_entries[i].name) + text_len(saved_entries[i].address) + 8u;
    }
    char *bytes = static_cast<char *>(s->host.heap_alloc(size ? size : 1u));
    if (!bytes) {
        return 0;
    }
    for (i = 0; i < saved_count; i++) {
        char digits[6];
        u32 value = saved_entries[i].port;
        u32 name_length = text_len(saved_entries[i].name);
        u32 address_length = text_len(saved_entries[i].address);
        cp(bytes + at, saved_entries[i].name, name_length);
        at += name_length;
        bytes[at++] = '\t';
        cp(bytes + at, saved_entries[i].address, address_length);
        at += address_length;
        bytes[at++] = '\t';
        u32 n = 0;
        do {
            digits[n++] = static_cast<char>('0' + value % 10u);
            value /= 10u;
        } while (value);
        for (u32 j = 0; j < n; j++) {
            bytes[at++] = digits[n - j - 1u];
        }
        bytes[at++] = '\n';
    }
    if (wt_fs_exists(SERVER_FILE, nullptr) && !wt_fs_delete_file(SERVER_FILE)) {
        s->host.heap_free(bytes);
        return 0;
    }
    if (!wt_fs_create_file(SERVER_FILE, at) || !wt_fs_open_file(SERVER_FILE, 1, &file)) {
        s->host.heap_free(bytes);
        return 0;
    }
    i = wt_fs_write(&file, 0, bytes, at, &written) && written == at;
    wt_fs_close_file(&file);
    s->host.heap_free(bytes);
    return static_cast<int>(i);
}

int server_repository_load() {
    WtFsFile file;
    u32 read = 0;
    u32 start = 0;
    u32 rejected = 0;
    if (loaded) {
        return 1;
    }
    loaded = 1;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_repository_load_begin());
    s64 file_size;
    if (!wt_fs_ensure_public_roots() || !wt_fs_file_size(SERVER_FILE, &file_size)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_repository_load_empty());
        return 1;
    }
    if (file_size <= 0 || file_size > 65536 || !wt_fs_open_file(SERVER_FILE, 0, &file)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_repository_load_failed(static_cast<s32>(file_size)));
        return 0;
    }
    char *bytes = static_cast<char *>(s->host.heap_alloc(static_cast<u32>(file_size) + 1u));
    if (!bytes) {
        wt_fs_close_file(&file);
        return 0;
    }
    if (!wt_fs_read(&file, 0, bytes, static_cast<u32>(file_size), &read) || read != static_cast<u32>(file_size)) {
        wt_fs_close_file(&file);
        s->host.heap_free(bytes);
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_server_repository_read_failed(static_cast<u32>(file_size), read));
        return 0;
    }
    wt_fs_close_file(&file);
    bytes[read] = 0;
    for (u32 i = 0; i <= read; i++) {
        if (i == read || bytes[i] == '\n') {
            u32 first = start;
            u32 second = start;
            while (first < i && bytes[first] != '\t') {
                first++;
            }
            second = first + 1u;
            while (second < i && bytes[second] != '\t') {
                second++;
            }
            if (first > start && second > first + 1u && second < i) {
                if (!append_loaded(bytes + start, first - start, bytes + first + 1u, second - first - 1u,
                                   bytes + second + 1u, i - second - 1u)) {
                    rejected++;
                }
            } else if (i > start) {
                rejected++;
            }
            start = i + 1u;
        }
    }
    s->host.heap_free(bytes);
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_repository_load_done(saved_count, rejected, read));
    return 1;
}
u32 server_repository_saved_count() {
    (void)server_repository_load();
    return saved_count;
}
const ServerEntry *server_repository_saved(u32 index) {
    (void)server_repository_load();
    return index < saved_count ? &saved_entries[index] : nullptr;
}
static int valid_entry(const ServerEntry *entry) {
    return entry && entry->name[0] && entry->address[0] && entry->port &&
           text_len(entry->name) < SERVER_ENTRY_NAME_BYTES && text_len(entry->address) < SERVER_ENTRY_ADDRESS_BYTES &&
           server_address_validate(entry->address) &&
           invite_code_parse(entry->address, nullptr) == INVITE_CODE_NOT_CODE;
}
int server_repository_save(const ServerEntry *entry, s32 replace_index) {
    ServerEntry previous;
    if (!valid_entry(entry) || !server_repository_load()) {
        return 0;
    }
    u32 previous_count = saved_count;
    if (replace_index >= 0) {
        if (static_cast<u32>(replace_index) >= saved_count) {
            return 0;
        }
        previous = saved_entries[replace_index];
        saved_entries[replace_index] = *entry;
    } else {
        if (!reserve(saved_count + 1u)) {
            return 0;
        }
        saved_entries[saved_count++] = *entry;
    }
    if (persist()) {
        return 1;
    }
    if (replace_index >= 0) {
        saved_entries[replace_index] = previous;
    } else {
        saved_count = previous_count;
        zero(&saved_entries[saved_count], sizeof(saved_entries[saved_count]));
    }
    return 0;
}
int server_repository_remove(u32 index) {
    if (!server_repository_load() || index >= saved_count) {
        return 0;
    }
    ServerEntry removed = saved_entries[index];
    for (u32 i = index + 1u; i < saved_count; i++) {
        saved_entries[i - 1u] = saved_entries[i];
    }
    saved_count--;
    zero(&saved_entries[saved_count], sizeof(saved_entries[saved_count]));
    if (persist()) {
        return 1;
    }
    for (u32 i = saved_count; i > index; i--) {
        saved_entries[i] = saved_entries[i - 1u];
    }
    saved_entries[index] = removed;
    saved_count++;
    return 0;
}
