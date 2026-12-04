#include "../session/connection_route.h"
#include "server_row_adapter.h"
#include <cstddef>
#include "server_address.h"
#include "../invites/invite_session.h"
#include "../../commands/native_types.h"
#include "../../internal.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../ui/framework/ui_localize.h"

enum {
    SERVER_ROW_SIZE = 0x20,
    CONNECTION_INFO_SIZE = 0x108,
};

struct ServerRow {
    NativeGstdString name;
    NativeGstdString description;
    u32 reserved[2];
    u32 current_players;
    u32 maximum_players;
    u32 native_join_version;
    void *connection;
};

static_assert(sizeof(ServerRow) == SERVER_ROW_SIZE, "ServerRow size");
static_assert(offsetof(ServerRow, reserved) == 8, "ServerRow.reserved");

struct ServerBrowserView {
    u8 reserved00[0x114];
    NativeVector rows;
    u32 count;
};
static_assert(offsetof(ServerBrowserView, rows) == 0x114, "ServerBrowserView.rows");
static_assert(offsetof(ServerBrowserView, count) == 0x120, "ServerBrowserView.count");
static_assert(sizeof(ServerBrowserView) == 0x124, "ServerBrowserView prefix");

struct ServerConnectionSlot {
    ServerConnectionSlot *next;
    DatagramEndpoint endpoint;
    u16 port;
    u8 resolved;
    char host[SERVER_ENTRY_ADDRESS_BYTES];
    /* the stock join copy uses LDM/STM, and the string/port fields are u32s */
    alignas(4) u8 connection[CONNECTION_INFO_SIZE];
};

static_assert(offsetof(ServerConnectionSlot, connection) % 4u == 0u, "Stock connection data must be word aligned");

using AllocateFn = void *(*)(u32, u32);
using DeallocateFn = void (*)(void *, u32, int);

constinit static ServerConnectionSlot *connections{};

static NativeVector *screen_rows(void *screen) {
    return screen ? &static_cast<ServerBrowserView *>(screen)->rows : nullptr;
}

static u32 vector_count(const NativeVector *vector) {
    if (!vector || !vector->begin || !vector->end) {
        return 0;
    }
    return (vector->end - vector->begin) / SERVER_ROW_SIZE;
}

static void row_destroy(ServerRow *row) {
    if (!row) {
        return;
    }
    if (row->name.handle) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&row->name);
    }
    if (row->description.handle) {
        reinterpret_cast<StrDtor>(SEAM_StrDtor)(&row->description);
    }
}

static int vector_reserve(NativeVector *vector, u32 required) {
    AllocateFn allocate = reinterpret_cast<AllocateFn>(SEAM_gstd_allocator_allocate);
    DeallocateFn release = reinterpret_cast<DeallocateFn>(SEAM_gstd_allocator_deallocate);
    if (!vector) {
        return 0;
    }
    u32 count = vector_count(vector);
    u32 capacity = vector->begin && vector->capacity ? (vector->capacity - vector->begin) / SERVER_ROW_SIZE : 0;
    if (required <= capacity) {
        return 1;
    }
    u32 next_capacity = capacity ? capacity : 1u;
    while (next_capacity < required) {
        next_capacity += (next_capacity >> 1) + 1u;
    }
    ServerRow *new_rows = static_cast<ServerRow *>(allocate(next_capacity * SERVER_ROW_SIZE, 0));
    if (!new_rows) {
        return 0;
    }
    zero(new_rows, next_capacity * SERVER_ROW_SIZE);
    ServerRow *old_rows = reinterpret_cast<ServerRow *>(vector->begin);
    for (u32 index = 0; index < count; index++) {
        reinterpret_cast<void *(*)(void *, void *)>(SEAM_gstd_string_copyCtor)(&new_rows[index].name,
                                                                               &old_rows[index].name);
        reinterpret_cast<void *(*)(void *, void *)>(SEAM_gstd_string_copyCtor)(&new_rows[index].description,
                                                                               &old_rows[index].description);
        cp(&new_rows[index].reserved, &old_rows[index].reserved, sizeof(ServerRow) - offsetof(ServerRow, reserved));
    }
    if (old_rows) {
        for (u32 index = 0; index < count; index++) {
            row_destroy(&old_rows[index]);
        }
        release(old_rows, capacity, 0);
    }
    vector->begin = reinterpret_cast<u32>(new_rows);
    vector->end = reinterpret_cast<u32>(new_rows + count);
    vector->capacity = reinterpret_cast<u32>(new_rows + next_capacity);
    return 1;
}

static ServerConnectionSlot *connection_for(const DatagramEndpoint *endpoint, const char *host, u16 port) {
    ServerConnectionSlot *slot = connections;
    u32 scratch = 0;
    while (slot) {
        if (slot->port == port && host && streq(slot->host, host)) {
            return slot;
        }
        slot = slot->next;
    }
    slot = static_cast<ServerConnectionSlot *>(s->host.heap_alloc(sizeof(*slot)));
    if (!slot) {
        return nullptr;
    }
    zero(slot, sizeof(*slot));
    if (endpoint) {
        slot->endpoint = *endpoint;
        slot->resolved = 1u;
    }
    slot->port = port;
    copy_text(slot->host, host, sizeof(slot->host) - 1);
    reinterpret_cast<ConnectionRoute *>(slot->connection)->type = 1u;
    reinterpret_cast<ConnectionRoute *>(slot->connection)->port = port;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&reinterpret_cast<ConnectionRoute *>(slot->connection)->host, host,
                                            &scratch);
    if (!reinterpret_cast<ConnectionRoute *>(slot->connection)->host.handle) {
        s->host.heap_free(slot);
        return nullptr;
    }
    slot->next = connections;
    connections = slot;
    return slot;
}

static int row_contains_connection(const NativeVector *vector, const void *connection) {
    if (!vector || !connection || !vector->begin || !vector->end) {
        return 0;
    }
    ServerRow *row = reinterpret_cast<ServerRow *>(vector->begin);
    ServerRow *end = reinterpret_cast<ServerRow *>(vector->end);
    while (row != end) {
        if (row->connection == connection) {
            return 1;
        }
        ++row;
    }
    return 0;
}

static int append_row(void *screen, const DiscoveryRecord *record, void *connection) {
    NativeVector *vector = screen_rows(screen);
    u32 scratch = 0;
    char address[SERVER_ENTRY_ADDRESS_BYTES];
    if (!vector || !record || !connection) {
        return 0;
    }
    if (row_contains_connection(vector, connection)) {
        return 1;
    }
    u32 count = vector_count(vector);
    if (!vector_reserve(vector, count + 1u)) {
        return 0;
    }
    ServerRow *row = &reinterpret_cast<ServerRow *>(vector->begin)[count];
    zero(row, sizeof(*row));
    address[0] = 0;
    (void)server_address_format(&record->endpoint, address, sizeof(address), 1);
    const char *title = address;
    if (record->world[0]) {
        title = record->world;
    } else if (record->name[0]) {
        title = record->name;
    }
    const char *subtitle = record->name[0] ? record->name : address;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&row->name, title, &scratch);
    scratch = 0;
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&row->description, subtitle, &scratch);
    if (!row->name.handle || !row->description.handle) {
        row_destroy(row);
        zero(row, sizeof(*row));
        return 0;
    }
    row->current_players = record->current_players < 0 ? 0u : static_cast<u32>(record->current_players);
    row->maximum_players = record->maximum_players < 0 ? 0u : static_cast<u32>(record->maximum_players);
    row->native_join_version = *reinterpret_cast<const u32 *>(SEAM_game_protocol_version);
    row->connection = connection;
    vector->end = reinterpret_cast<u32>(row + 1);
    static_cast<ServerBrowserView *>(screen)->count = count + 1u;
    return 1;
}

void server_row_adapter_reset_connections() {
    ServerConnectionSlot *slot = connections;
    while (slot) {
        ServerConnectionSlot *next = slot->next;
        if (reinterpret_cast<ConnectionRoute *>(slot->connection)->host.handle) {
            reinterpret_cast<StrDtor>(SEAM_StrDtor)(slot->connection + 4u);
        }
        s->host.heap_free(slot);
        slot = next;
    }
    connections = nullptr;
}

void server_row_adapter_clear(void *screen) {
    NativeVector *vector = screen_rows(screen);
    if (!vector || !vector->begin) {
        return;
    }
    ServerRow *row = reinterpret_cast<ServerRow *>(vector->begin);
    ServerRow *end = reinterpret_cast<ServerRow *>(vector->end);
    while (row != end) {
        row_destroy(row++);
    }
    vector->end = vector->begin;
    static_cast<ServerBrowserView *>(screen)->count = 0;
}

u32 server_row_adapter_count(const void *screen) {
    if (!screen) {
        return 0;
    }
    return vector_count(&static_cast<const ServerBrowserView *>(screen)->rows);
}

const void *server_row_adapter_connection(const void *screen, u32 index) {
    if (!screen) {
        return nullptr;
    }
    const NativeVector *vector = &static_cast<const ServerBrowserView *>(screen)->rows;
    if (index >= vector_count(vector)) {
        return nullptr;
    }
    const ServerRow *rows = reinterpret_cast<const ServerRow *>(vector->begin);
    return rows[index].connection;
}

int server_row_adapter_append_record(void *screen, const DiscoveryRecord *record) {
    char host[SERVER_ENTRY_ADDRESS_BYTES];
    if (!screen || !record || !server_address_format(&record->endpoint, host, sizeof(host), 0)) {
        return 0;
    }
    ServerConnectionSlot *slot = connection_for(&record->endpoint, host, record->endpoint.port);
    return slot ? append_row(screen, record, slot->connection) : 0;
}

int server_row_adapter_append_entry(void *screen, const ServerEntry *entry, const DiscoveryRecord *status) {
    DiscoveryRecord record;
    DatagramEndpoint endpoint;
    const DatagramEndpoint *resolved = nullptr;
    if (!screen || !entry) {
        return 0;
    }
    zero(&record, sizeof(record));
    if (!server_address_validate(entry->address)) {
        return 0;
    }
    if (server_address_lookup_cached(entry->address, entry->port, &endpoint)) {
        record.endpoint = endpoint;
        resolved = &endpoint;
    }
    record.protocol = PROTOCOL_VERSION;
    record.current_players = -1;
    record.maximum_players = -1;
    ui_localized_label(record.name, sizeof(record.name), "progressScreen.message.locating", "Locating server...");
    char code[INVITE_CODE_BYTES];
    if (invite_code_parse(entry->address, code) == INVITE_CODE_VALID) {
        ui_localized_label(record.name, sizeof(record.name), "selectServer.inviteCode", "Invite: ");
        append_text_checked(record.name, sizeof(record.name), code);
    }
    if (status) {
        record = *status;
    }
    copy_text(record.world, entry->name, sizeof(record.world) - 1);
    ServerConnectionSlot *slot = connection_for(resolved, entry->address, entry->port);
    return slot ? append_row(screen, &record, slot->connection) : 0;
}

int server_row_adapter_invite_code(const void *connection, char code[INVITE_CODE_BYTES]) {
    if (!connection || !code) {
        return 0;
    }
    u32 handle = static_cast<const ConnectionRoute *>(connection)->host.handle;
    if (!handle || *reinterpret_cast<const u32 *>(handle - 4) != INVITE_CODE_LENGTH) {
        return 0;
    }
    char text[INVITE_CODE_BYTES];
    cp(text, reinterpret_cast<const void *>(handle), INVITE_CODE_LENGTH);
    text[INVITE_CODE_LENGTH] = 0;
    return invite_code_parse(text, code) == INVITE_CODE_VALID;
}

int server_row_adapter_connection_endpoint(const void *connection, DatagramEndpoint *endpoint) {
    char code[INVITE_CODE_BYTES];
    if (server_row_adapter_invite_code(connection, code)) {
        return invite_session_endpoint(code, endpoint);
    }
    ServerConnectionSlot *slot = connections;
    if (!connection) {
        return 0;
    }
    u32 host_handle = static_cast<const ConnectionRoute *>(connection)->host.handle;
    u32 host_length = host_handle ? *reinterpret_cast<const u32 *>(host_handle - 4u) : 0u;
    u32 port = static_cast<const ConnectionRoute *>(connection)->port;
    while (slot) {
        if (slot->connection == connection) {
            if (!slot->resolved) {
                if (!server_address_resolve(slot->host, slot->port, &slot->endpoint)) {
                    return 0;
                }
                slot->resolved = 1u;
            }
            if (endpoint) {
                *endpoint = slot->endpoint;
            }
            return 1;
        }
        if (host_handle && port == slot->port) {
            u32 index = 0;
            while (index < host_length && slot->host[index] &&
                   slot->host[index] == reinterpret_cast<const char *>(host_handle)[index]) {
                ++index;
            }
            if (index == host_length && slot->host[index] == 0) {
                if (!slot->resolved) {
                    if (!server_address_resolve(slot->host, slot->port, &slot->endpoint)) {
                        return 0;
                    }
                    slot->resolved = 1u;
                }
                if (endpoint) {
                    *endpoint = slot->endpoint;
                }
                return 1;
            }
        }
        slot = slot->next;
    }
    return 0;
}
