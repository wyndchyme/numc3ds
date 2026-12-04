#include "../../diagnostics/resourcepack/service_trace.h"
#include "pack_storage_cache.h"
#include "server_pack_session.h"
#include "server_pack_native.h"
#include "download/pack_file_downloader.h"
#include "conversion/pack_stack_cache.h"
#include "../ui/screens/resource_pack/server_pack_prompt.h"
#include "../state.h"
#include "../../diagnostics/network_debug.h"
#include "resource_pack_packet_views.h"
#include "../network/network_views.h"

enum {
    SESSION_WAIT_PROMPT,
    SESSION_PROMPT_OPEN,
    SESSION_ACCEPTED,
    SESSION_DECLINED,
    SESSION_DOWNLOADING,
    SESSION_WAIT_STACK,
    SESSION_FINGERPRINT,
    SESSION_COMPILE,
    SESSION_ACTIVE,
    SESSION_TIMEOUT_MS = 60000
};

struct SessionDownload {
    ServerPackOffer offer;
    char wire_id[128];
    void *handler;
    PackFileDownloader *download;
    int complete;
};

struct ServerPackSession {
    void *handler;
    ServerPackOffer offers[SERVER_PACK_LIMIT];
    SessionDownload downloads[SERVER_PACK_LIMIT];
    u32 count;
    u32 complete_count;
    u32 download_cursor;
    u32 stage;
    u32 waiting_since;
    int required;
    int canceled;
    ServerPackPrompt *prompt;
    ServerPackNative *native;
    void *stack_packet;
    PackStackFingerprint *fingerprint;
    PackStackCache *compiled;
};

constinit static ServerPackSession *session{};
constinit static u32 dispatch_depth{};
constinit static int resource_pack_failure{};

static u32 now_ms() {
    return (reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS))();
}

static void report_failure() {
    void *handler = session ? session->handler : nullptr;
    resource_pack_failure = 1;
    if (session) {
        session->canceled = 1;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_pack_failure(session != nullptr, session ? session->stage : 0,
                                                                       session ? session->count : 0,
                                                                       session ? session->complete_count : 0));
    server_pack_packets_fail(handler);
}

int server_pack_session_failure_pending() {
    return resource_pack_failure;
}

void server_pack_session_clear_failure() {
    resource_pack_failure = 0;
}

static int loading_active() {
    if (!session || session->canceled || !session->count) {
        return 0;
    }
    switch (session->stage) {
        case SESSION_DOWNLOADING:
        case SESSION_FINGERPRINT:
        case SESSION_COMPILE:
            return 1;
        case SESSION_WAIT_STACK:
            return session->complete_count == session->count;
        default:
            return 0;
    }
}

const char *server_pack_session_loading_key() {
    if (!loading_active()) {
        return nullptr;
    }
    if (session->stage >= SESSION_FINGERPRINT) {
        return "progressScreen.title.applyingPacks";
    }
    if (session->stage == SESSION_DOWNLOADING) {
        int preparing = 1;
        for (u32 i = 0; i < session->count; i++) {
            if (!session->downloads[i].complete && !pack_file_download_preparing(session->downloads[i].download)) {
                preparing = 0;
            }
        }
        if (preparing) {
            return "progressScreen.title.applyingPacks";
        }
        return "progressScreen.message.downloadingContent";
    }
    return "progressScreen.message.initializingDownload";
}

float server_pack_session_loading_percent() {
    double received = 0.0;
    double total = 0.0;
    if (!session || !session->count) {
        return 0.0f;
    }
    for (u32 index = 0; index < session->count; index++) {
        SessionDownload *download = &session->downloads[index];
        total += download->offer.size;
        received += download->complete ? download->offer.size : pack_file_download_received(download->download);
    }
    return total > 0.0 ? static_cast<float>(received * 100.0 / total) : 0.0f;
}

void server_pack_session_reset() {
    ServerPackSession *closing = session;
    if (!closing) {
        return;
    }
    closing->canceled = 1;
    if (dispatch_depth) {
        return;
    }
    session = nullptr;
    if (closing->prompt) {
        server_pack_prompt_cancel(closing->prompt);
    }
    for (u32 index = 0; index < closing->count; index++) {
        pack_file_download_cancel(closing->downloads[index].download);
        zero(closing->downloads[index].offer.content_key, sizeof(closing->downloads[index].offer.content_key));
        zero(closing->offers[index].content_key, sizeof(closing->offers[index].content_key));
    }
    pack_stack_cache_close(closing->compiled);
    server_pack_packets_release(closing->stack_packet);
    server_pack_native_close(closing->native);
    s->host.heap_free(closing);
}

static void finish_dispatch() {
    dispatch_depth--;
    if (!dispatch_depth && session && session->canceled) {
        server_pack_session_reset();
    }
}

static void on_prompt_closed(void *context, ServerPackChoice choice) {
    ServerPackSession *current = static_cast<ServerPackSession *>(context);
    if (session != current || current->canceled) {
        return;
    }
    current->prompt = nullptr;
    if (choice == SERVER_PACK_DOWNLOAD) {
        current->stage = SESSION_ACCEPTED;
    } else if (choice == SERVER_PACK_SKIP && !current->required) {
        current->stage = SESSION_DECLINED;
    } else {
        current->canceled = 1;
    }
}

void server_pack_session_offer(void *handler, const void *packet, int invalid_keys) {
    void *game;
    server_pack_session_reset();
    server_pack_session_clear_failure();
    if (session || !handler || !packet) {
        return;
    }
    session = static_cast<ServerPackSession *>(s->host.heap_alloc(sizeof(*session)));
    if (!session) {
        server_pack_packets_fail(handler);
        return;
    }
    zero(session, sizeof(*session));
    session->handler = handler;
    session->waiting_since = now_ms();
    dispatch_depth++;
    if (invalid_keys || !server_pack_packets_offers(packet, session->offers, &session->count, &session->required)) {
        report_failure();
    } else if (!session->count) {
        session->stage = SESSION_WAIT_STACK;
        if (!server_pack_packets_response(handler, 3, nullptr, 0)) {
            report_failure();
        }
    } else {
        game = static_cast<ClientNetworkHandlerView *>(handler)->game;
        session->native = server_pack_native_begin(game);
        if (!session->native) {
            report_failure();
        } else {
            for (u32 index = 0; index < session->count; index++) {
                session->downloads[index].offer = session->offers[index];
                session->downloads[index].handler = handler;
                int local = server_pack_native_use_local(session->native, &session->offers[index]);
                if (local < 0) {
                    report_failure();
                    break;
                }
                if (local) {
                    session->downloads[index].complete = 1;
                    session->complete_count++;
                    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                                          diagnostic_server_pack_session_offer_local(session->offers[index].uuid));
                    continue;
                }
                char path[PACK_CACHE_PATH_BYTES];
                if (pack_cache_find_offer(session->offers[index].uuid, session->offers[index].version, path)) {
                    if (!server_pack_native_register(session->native, &session->offers[index], path)) {
                        report_failure();
                        break;
                    }
                    session->downloads[index].complete = 1;
                    session->complete_count++;
                    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                                          diagnostic_server_pack_session_offer_cache_hit(session->offers[index].uuid));
                }
            }
            if (!session->canceled && session->complete_count == session->count) {
                session->stage = SESSION_WAIT_STACK;
                if (!server_pack_packets_response(handler, 3, nullptr, 0)) {
                    report_failure();
                }
            } else if (!session->canceled) {
                session->stage = SESSION_WAIT_PROMPT;
            }
        }
    }
    finish_dispatch();
}

int server_pack_session_stack(void *handler, const void *packet) {
    int consumed = 1;
    if (!session || session->handler != handler) {
        return 0;
    }
    dispatch_depth++;
    if (session->stage == SESSION_WAIT_STACK && !session->canceled) {
        if (!session->count) {
            consumed = 0;
            session->stage = SESSION_ACTIVE;
        } else if (!session->complete_count) {
            session->stage = SESSION_ACTIVE;
            if (!server_pack_packets_response(handler, 4, nullptr, 0)) {
                report_failure();
            }
        } else {
            session->stack_packet = server_pack_packets_copy_stack(packet);
            if (session->stack_packet) {
                session->fingerprint = server_pack_native_prepare(session->native, session->stack_packet);
            }
            if (!session->fingerprint) {
                report_failure();
            } else {
                session->stage = SESSION_FINGERPRINT;
            }
        }
    } else if (!session->canceled) {
        report_failure();
    }
    finish_dispatch();
    return consumed;
}

static SessionDownload *find_download(const NativeGstdString *id) {
    char name[128];
    if (!session || !server_pack_packets_text(id, name, sizeof(name))) {
        return nullptr;
    }
    for (u32 index = 0; index < session->count; index++) {
        SessionDownload *download = &session->downloads[index];
        char versioned[128];
        u32 length = text_len(download->offer.uuid);
        u32 version_length = text_len(download->offer.version);
        if (download->wire_id[0] && streq(download->wire_id, name)) {
            return download;
        }
        cp(versioned, download->offer.uuid, length);
        versioned[length++] = '_';
        cp(versioned + length, download->offer.version, version_length + 1);
        if (streq(download->offer.uuid, name) || streq(versioned, name)) {
            return download;
        }
    }
    return nullptr;
}

static int request_chunk(void *context, const char *, u32 index) {
    SessionDownload *download = static_cast<SessionDownload *>(context);
    return session && !session->canceled && server_pack_packets_request(download->handler, download->wire_id, index);
}

static int read_checksum(const NativeGstdString *value, u8 checksum[32]) {
    const char *bytes;
    u32 length;
    if (!native_string_view(value, &bytes, &length)) {
        return 0;
    }
    if (length == 32) {
        cp(checksum, bytes, 32);
        return 1;
    }
    if (length != 64) {
        return 0;
    }
    zero(checksum, 32);
    for (u32 index = 0; index < 64; index++) {
        char digit = bytes[index];
        u32 number;
        if (digit >= '0' && digit <= '9') {
            number = digit - '0';
        } else if ((digit | 32) >= 'a' && (digit | 32) <= 'f') {
            number = (digit | 32) - 'a' + 10;
        } else {
            return 0;
        }
        checksum[index / 2] = (checksum[index / 2] << 4) | number;
    }
    return 1;
}

void server_pack_session_data_info(void *handler, const void *packet) {
    u8 checksum[32];
    if (!session || session->handler != handler || session->canceled || session->stage != SESSION_DOWNLOADING) {
        return;
    }
    const ResourcePackDataInfoPacketView *info = static_cast<const ResourcePackDataInfoPacketView *>(packet);
    dispatch_depth++;
    SessionDownload *download = find_download(&info->pack_id);
    u64 size = info->file_size;
    {
        const char *checksum_bytes = nullptr;
        u32 checksum_length = 0;
        native_string_view(&info->hash, &checksum_bytes, &checksum_length);
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_server_pack_session_data_info(
                                                download != nullptr, static_cast<u32>(size),
                                                static_cast<u32>(size >> 32), download ? download->offer.size : 0,
                                                info->chunk_size, info->chunk_count, checksum_length));
    }
    if (!download || !size || size > 0x7FFFFFFFu || !read_checksum(&info->hash, checksum)) {
        report_failure();
    } else if (!download->download && !download->complete) {
        download->offer.size = static_cast<u32>(size);
        if (server_pack_packets_text(&info->pack_id, download->wire_id, sizeof(download->wire_id))) {
            download->download =
                pack_file_download_begin(download->offer.uuid, download->offer.version, static_cast<u32>(size),
                                         info->chunk_size, info->chunk_count, checksum, request_chunk, download,
                                         download->offer.content_key, download->offer.key_length);
        }
        if (!download->download) {
            report_failure();
        }
    }
    finish_dispatch();
}

void server_pack_session_chunk(void *handler, const void *packet) {
    if (!session || session->handler != handler || session->canceled || session->stage != SESSION_DOWNLOADING) {
        return;
    }
    const ResourcePackChunkDataPacketView *chunk = static_cast<const ResourcePackChunkDataPacketView *>(packet);
    dispatch_depth++;
    SessionDownload *download = find_download(&chunk->pack_id);
    const ServerPackNativeVector *data;
    data = &chunk->data;
    u32 length = reinterpret_cast<u32>(data->end) - reinterpret_cast<u32>(data->begin);
    if (!download || reinterpret_cast<u32>(data->end) < reinterpret_cast<u32>(data->begin) || length > 1024u * 1024u ||
        (!download->complete &&
         (!download->download ||
          !pack_file_download_chunk(download->download, chunk->chunk_index, chunk->offset, data->begin, length)))) {
        report_failure();
    }
    finish_dispatch();
}

static int update_downloads(u32 now) {
    u32 index = session->download_cursor++ % session->count;
    SessionDownload *download = &session->downloads[index];
    if (download->complete) {
        return 0;
    }
    if (!download->download) {
        return static_cast<u32>(now - session->waiting_since) >= SESSION_TIMEOUT_MS ? -1 : 0;
    }
    int result = pack_file_download_update(download->download, now);
    if (result == 1) {
        if (!server_pack_native_register(session->native, &download->offer,
                                         pack_file_download_path(download->download))) {
            return -1;
        }
        pack_file_download_cancel(download->download);
        download->download = nullptr;
        download->complete = 1;
        zero(download->offer.content_key, sizeof(download->offer.content_key));
        download->offer.key_length = 0;
        zero(session->offers[index].content_key, sizeof(session->offers[index].content_key));
        session->offers[index].key_length = 0;
        session->complete_count++;
        if (session->complete_count == session->count) {
            session->stage = SESSION_WAIT_STACK;
            session->waiting_since = now;
            return server_pack_packets_response(session->handler, 3, nullptr, 0) ? 0 : -1;
        }
    }
    return result < 0 ? -1 : 0;
}

static int request_missing_packs() {
    u32 count = session->count - session->complete_count;
    ServerPackOffer *offers = static_cast<ServerPackOffer *>(s->host.heap_alloc(count * sizeof(*offers)));
    u32 used = 0;
    if (!offers) {
        return -1;
    }
    for (u32 index = 0; index < session->count; index++) {
        if (!session->downloads[index].complete) {
            offers[used++] = session->offers[index];
        }
    }
    int result = server_pack_packets_response(session->handler, 2, offers, used);
    zero(offers, count * sizeof(*offers));
    s->host.heap_free(offers);
    return result ? 0 : -1;
}

int server_pack_session_tick(void *owner) {
    int changed = 0;
    int result = 0;
    if (!session || dispatch_depth) {
        return 0;
    }
    if (session->canceled) {
        dispatch_depth++;
        report_failure();
        finish_dispatch();
        return 1;
    }
    dispatch_depth++;
    u32 now = now_ms();
    switch (session->stage) {
        case SESSION_WAIT_PROMPT:
            if (owner) {
                session->stage = SESSION_PROMPT_OPEN;
                session->prompt = server_pack_prompt_open(owner, session->required, on_prompt_closed, session);
                result = session->prompt ? 0 : -1;
                changed = 1;
            }
            break;
        case SESSION_ACCEPTED:
            session->stage = SESSION_DOWNLOADING;
            session->waiting_since = now;
            result = request_missing_packs();
            break;
        case SESSION_DECLINED:
            session->complete_count = 0;
            session->stage = SESSION_WAIT_STACK;
            session->waiting_since = now;
            result = server_pack_packets_response(session->handler, 3, nullptr, 0) ? 0 : -1;
            break;
        case SESSION_DOWNLOADING:
            result = update_downloads(now);
            break;
        case SESSION_WAIT_STACK:
            result = static_cast<u32>(now - session->waiting_since) >= SESSION_TIMEOUT_MS ? -1 : 0;
            break;
        case SESSION_FINGERPRINT:
            for (u32 step = 0; step < 64; step++) {
                result = pack_stack_fingerprint_step(session->fingerprint);
                if (result || static_cast<u32>(now_ms() - now) >= 8) {
                    break;
                }
            }
            if (result == 1) {
                session->compiled = pack_stack_cache_begin(pack_stack_fingerprint_recipe(session->fingerprint));
                result = session->compiled ? 0 : -1;
                session->stage = SESSION_COMPILE;
            }
            break;
        case SESSION_COMPILE:
            for (u32 step = 0; step < 64; step++) {
                result = pack_stack_cache_step(session->compiled);
                if (result || static_cast<u32>(now_ms() - now) >= 8) {
                    break;
                }
            }
            if (result == 1) {
                const char *directory = pack_stack_cache_path(session->compiled);
                result = 0;
                if (!server_pack_native_set_compiled(session->native, directory)) {
                    result = -1;
                }
                if (!result && !server_pack_native_apply(session->native, session->stack_packet)) {
                    result = -1;
                }
                if (!result && (session->canceled || !server_pack_packets_response(session->handler, 4, nullptr, 0))) {
                    result = -1;
                }
                if (!result) {
                    session->stage = SESSION_ACTIVE;
                    pack_stack_cache_close(session->compiled);
                    session->compiled = nullptr;
                    server_pack_native_release_preparation(session->native);
                    session->fingerprint = nullptr;
                    server_pack_packets_release(session->stack_packet);
                    session->stack_packet = nullptr;
                }
                changed = 1;
            }
            break;
        default:
            break;
    }
    if (result < 0) {
        report_failure();
        changed = 1;
    }
    finish_dispatch();
    return changed;
}
