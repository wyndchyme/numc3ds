#include "../../diagnostics/resourcepack/service_trace.h"

#include "host_pack_upload.h"
#include "host_pack_archives.h"
#include "host_pack_peer.h"
#include "server_pack_packets.h"
#include "../network/auth/crypto.h"
#include "../hook_manager.h"
#include "../state.h"
#include "../../diagnostics/network_debug.h"
#include "resource_pack_packet_views.h"
#include "../network/network_views.h"

enum {
    PACK_UPLOADER_VTBL_SEND = 3,
    PACKET_SENDER_VTBL_SEND_TO_USER = 3,
    PACK_RESPONSE_DOWNLOAD = 2,
};

constinit static NuMC3DS_Hook upload_hook{}, picker_hook{}, request_hook{}, manager_lookup_hook{},
    manager_existing_hook{};
constinit static NuMC3DS_Hook response_hook{}, update_hook{}, destroy_hook{}, builtin_hook{};

struct PendingUpload {
    PendingUpload *next;
    void *manager;
    NativeGstdString id;
    char uuid[64];
    HostPackFormat format;
};
constinit static PendingUpload *pending{};
constinit static u32 pending_count{};
enum { MAX_PENDING_UPLOADS = SERVER_PACK_LIMIT * 8, UPLOAD_CHUNK_BYTES = 65536 };

static void release_pending(PendingUpload *upload) {
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&upload->id);
    s->host.heap_free(upload);
    pending_count--;
}

[[gnu::used]] static void cancel_manager(void *manager) asm("cancel_manager");
[[gnu::used]] static void cancel_manager(void *manager) {
    PendingUpload **link = &pending;
    while (*link) {
        PendingUpload *upload = *link;
        if (upload->manager == manager) {
            *link = upload->next;
            release_pending(upload);
        } else {
            link = &upload->next;
        }
    }
}
void host_pack_upload_cancel() {
    while (pending) {
        PendingUpload *upload = pending;
        pending = upload->next;
        static_cast<FileUploadManagerView *>(upload->manager)->state = FILE_UPLOAD_FAILED;
        release_pending(upload);
    }
}

/* entry follows the destructor's vtable load into r1, Cancel before the manager
   is freed, then replay the displaced prologue with registers and SP intact */
[[gnu::naked]] static void on_destroy() {
    __asm__ volatile(
        "push {r0-r3,r12,lr}\n"
        "bl cancel_manager\n"
        "pop {r0-r3,r12,lr}\n"
        "push {r4-r8,lr}\n"
        "str r1,[r0],#0x6c\n"
        "ldr pc,=" NUMC3DS_SEAM_ASM(SEAM_FileUploadManager_destructResume) "\n");
}

/* entry r0 is a pack, Allow selected built-in resource packs through the UUID
   matching loop. r0 and flags match the existing non-built-in branch */
[[gnu::naked]] static void allow_builtin() {
    __asm__ volatile(
        "mov r0,#0\n"
        "cmp r0,#0\n"
        "ldr pc,=" NUMC3DS_SEAM_ASM(SEAM_HostPack_resourceBuiltinResume) "\n");
}

static void on_response(void *handler, void *identifier, void *packet) {
    HostPackFormat previous = host_pack_peer_format();
    if (static_cast<const ResourcePackClientResponsePacketView *>(packet)->status == PACK_RESPONSE_DOWNLOAD) {
        host_pack_peer_begin(static_cast<ServerNetworkHandlerView *>(handler)->network, identifier);
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(response_hook.trampoline)(handler, identifier, packet);
    host_pack_peer_end(previous);
}
struct UploadCallback {
    void *context;
    u32 reserved[2];
    void *invoke;
};
static_assert(sizeof(UploadCallback) == 16, "Native callback layout");
static void on_pick_file(void *picker, NativeGstdString *path, void *callback);

static void on_initialized(UploadCallback *callback, const u8 *success) {
    if (!*success) {
        static_cast<FileUploadManagerView *>(callback->context)->state = FILE_UPLOAD_FAILED;
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_host_pack_upload_host_upload_initialized(*success));
}

/* the CTR picker and uploader complete synchronously, their callback contexts are borrowed and stay in the
   connection's native upload-manager map */
static void on_picked(UploadCallback *callback, const u8 *success, const UploadFileInfo *info) {
    u8 *manager = static_cast<u8 *>(callback->context);
    if (!*success) {
        manager[80] = 5;
        return;
    }
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(manager + 16, &info->path);
    *reinterpret_cast<u64 *>(manager + 24) = info->size;
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(manager + 32, &info->checksum);
    reinterpret_cast<void (*)(void *)>(SEAM_FileUploadManager_generateMultiPartHelper)(manager);
    void *uploader = *reinterpret_cast<void **>(manager + 96);
    UploadCallback initialized = {manager, {0, 0}, reinterpret_cast<void *>(on_initialized)};
    reinterpret_cast<void (*)(void *, void *, const void *, u32, void *)>(
        (*static_cast<void ***>(uploader))[PACK_UPLOADER_VTBL_SEND])(
        uploader, callback->reserved, manager + 16, *reinterpret_cast<u32 *>(manager + 84), &initialized);
}

/* entry r1 is the connection's map, move it to r4 for the synchronous lookup, preserving all other registers, flags,
   and SP */
[[gnu::naked]] static void borrow_upload_map() {
    __asm__ volatile(
        "mov r4,r1\n"
        "ldr pc,=" NUMC3DS_SEAM_ASM(SEAM_PackUploadManager_lookupMapResume) "\n");
}

/* entry r1 is the source map and SP+0x20 is the destination
   call the native copy constructor, preserving r2/lr and stack alignment
   remaining volatile registers and flags follow the native call ABI */
[[gnu::naked]] static void copy_owned_upload_map() {
    __asm__ volatile("add r0,sp,#32\n"
                     "push {r2,lr}\n"
                     "ldr r12,=" NUMC3DS_SEAM_ASM(SEAM_PackUploadManager_copyMap) "\n"
                     "blx r12\n"
                     "pop {r2,lr}\n"
                     "ldr pc,=" NUMC3DS_SEAM_ASM(SEAM_PackUploadManager_existingMapResume) "\n");
}

static void string_bytes(NativeGstdString *out, const void *bytes, u32 size) {
    u32 *base = reinterpret_cast<u32 *(*)(u32, u32, u32)>(SEAM_gstd_string_allocate)(0, size, size);
    out->handle = base ? reinterpret_cast<u32>(base + 3) : 0;
    if (base) {
        cp(reinterpret_cast<void *>(out->handle), bytes, size);
        reinterpret_cast<u8 *>(out->handle)[size] = 0;
    }
}

static void start_upload(void *manager, NativeGstdString *id, const char *archive, void *location) {
    NativeGstdString path;
    u32 allocator = 0;
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&path, archive ? archive : "", &allocator);
    if (!archive) {
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(&path, location);
    }
    static_cast<FileUploadManagerView *>(manager)->chunk_size = UPLOAD_CHUNK_BYTES;
    static_cast<FileUploadManagerView *>(manager)->state = FILE_UPLOAD_STARTED;
    UploadCallback picked = {manager, {id->handle, 0}, reinterpret_cast<void *>(on_picked)};
    on_pick_file(nullptr, &path, &picked);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&path);
}

static void on_upload(void *manager, void *id, void *location, int is_zip) {
    const UploadFileInfo *existing = &static_cast<FileUploadManagerView *>(manager)->file;
    const char *value;
    u32 path_size;
    u32 checksum_size;
    if (existing->size && native_string_view(&existing->path, &value, &path_size) && path_size &&
        native_string_view(&existing->checksum, &value, &checksum_size) && checksum_size) {
        return;
    }
    for (PendingUpload *upload = pending; upload; upload = upload->next) {
        if (upload->manager == manager) {
            return;
        }
    }
    char uuid[64] = {};
    const HostPackArchive *archive =
        server_pack_packets_text(static_cast<const NativeGstdString *>(id), uuid, sizeof(uuid))
            ? host_pack_archives_find(uuid, nullptr)
            : nullptr;
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                          diagnostic_host_pack_upload_host_upload_requested(uuid, archive != nullptr, is_zip));
    if (!archive) {
        if (is_zip) {
            start_upload(manager, static_cast<NativeGstdString *>(id), nullptr, location);
        } else {
            static_cast<FileUploadManagerView *>(manager)->state = FILE_UPLOAD_FAILED;
        }
        return;
    }
    PendingUpload *upload = static_cast<PendingUpload *>(
        pending_count < MAX_PENDING_UPLOADS ? s->host.heap_alloc(sizeof(*upload)) : nullptr);
    if (!upload) {
        static_cast<FileUploadManagerView *>(manager)->state = FILE_UPLOAD_FAILED;
        return;
    }
    zero(upload, sizeof(*upload));
    u32 allocator = 0;
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&upload->id, "", &allocator);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(&upload->id, id);
    cp(upload->uuid, uuid, sizeof(uuid));
    upload->manager = manager;
    upload->format = host_pack_peer_format();
    upload->next = pending;
    pending = upload;
    pending_count++;
    static_cast<FileUploadManagerView *>(manager)->state = FILE_UPLOAD_STARTED;
}

static void on_update(void *network) {
    reinterpret_cast<void (*)(void *)>(update_hook.trampoline)(network);
    PendingUpload **link = &pending;
    while (*link) {
        PendingUpload *upload = *link;
        const HostPackFile *file;
        int result = host_pack_archives_request(upload->uuid, upload->format, &file);
        if (!result) {
            link = &upload->next;
            continue;
        }
        *link = upload->next;
        if (result == 1) {
            start_upload(upload->manager, &upload->id, file->archive, nullptr);
        } else {
            static_cast<FileUploadManagerView *>(upload->manager)->state = FILE_UPLOAD_FAILED;
        }
        release_pending(upload);
    }
}

static void on_pick_file(void *, NativeGstdString *path, void *callback) {
    UploadFileInfo info;
    char name[WT_FS_MAX_PATH];
    WtFsFile file = {};
    long long size = 0;
    u8 checksum[32];
    u8 *bytes = nullptr;
    u8 success = 0;
    u32 offset = 0;
    u32 read;
    u32 allocator = 0;
    zero(&info, sizeof(info));
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&info.path, "", &allocator);
    reinterpret_cast<void (*)(void *, const char *, void *)>(SEAM_StrCtor)(&info.checksum, "", &allocator);
    const HostPackFile *cached =
        server_pack_packets_text(path, name, sizeof(name)) ? host_pack_archives_path(name) : nullptr;
    if (cached) {
        cp(checksum, cached->checksum, 32);
        size = cached->size;
        success = 1;
    } else if (server_pack_packets_text(path, name, sizeof(name)) && wt_fs_file_size(name, &size) && size > 0 &&
               size <= 0x7FFFFFFF && wt_fs_open_file(name, 0, &file) &&
               (bytes = static_cast<u8 *>(s->host.heap_alloc(16384)))) {
        Sha256Context hash;
        sha256_init(&hash);
        success = 1;
        while (success && offset < static_cast<u32>(size)) {
            u32 count = static_cast<u32>(size) - offset;
            if (count > 16384) {
                count = 16384;
            }
            success = wt_fs_read(&file, offset, bytes, count, &read) && read == count;
            if (success) {
                sha256_update(&hash, bytes, count);
            }
            offset += count;
        }
        if (success) {
            sha256_final(&hash, checksum);
        }
    }
    if (success) {
        NativeGstdString digest;
        string_bytes(&digest, checksum, 32);
        success = digest.handle != 0;
        if (success) {
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(&info.path, path);
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(&info.checksum, &digest);
            reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&digest);
            info.size = size;
        }
    }
    if (file.handle) {
        wt_fs_close_file(&file);
    }
    if (bytes) {
        s->host.heap_free(bytes);
    }
    reinterpret_cast<void (*)(void *, const u8 *, const void *)>((static_cast<UploadCallback *>(callback))->invoke)(
        callback, &success, &info);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&info.checksum);
    reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&info.path);
}

/* ServerFileChunkUploader packet layout from Bedrock, the 3DS uploader's vtable omits packet construction and keeps
   the file/packet ABI */
static void send_chunk(ServerFileChunkUploaderView *uploader, const UploadFileInfo *file, u32 index, u64 offset,
                       void *bytes, u32 count) {
    const char *expected, *actual;
    u32 expected_size, actual_size;
    if (!native_string_view(&uploader->checksum, &expected, &expected_size) ||
        !native_string_view(&file->checksum, &actual, &actual_size) || expected_size != actual_size ||
        __builtin_memcmp(expected, actual, expected_size)) {
        return;
    }
    ResourcePackChunkDataPacketView *packet = nullptr;
    reinterpret_cast<void (*)(void **, u32)>(SEAM_MinecraftPackets_createPacket)(reinterpret_cast<void **>(&packet),
                                                                                 0x54);
    if (!packet) {
        return;
    }
    u8 *payload =
        static_cast<u8 *>(reinterpret_cast<void *(*)(u32, void *)>(SEAM_gstd_allocator_allocate)(count, nullptr));
    if (payload) {
        cp(payload, bytes, count);
        reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(&packet->pack_id, &uploader->pack_id);
        packet->chunk_index = index;
        packet->offset = offset;
        packet->data.begin = payload;
        packet->data.end = payload + count;
        packet->data.capacity = payload + count;
        void *sender = uploader->sender;
        reinterpret_cast<void (*)(void *, void *, void *)>(
            (*static_cast<void ***>(sender))[PACKET_SENDER_VTBL_SEND_TO_USER])(sender, uploader->recipient, packet);
    }
    server_pack_packets_release(packet);
}

static void on_chunk_request(void *handler, void *identifier, void *packet) {
    const ServerNetworkHandlerView *server = static_cast<const ServerNetworkHandlerView *>(handler);
    const ResourcePackChunkRequestPacketView *request = static_cast<const ResourcePackChunkRequestPacketView *>(packet);
    FileUploadManagerView *manager = reinterpret_cast<FileUploadManagerView *(*)(void *, void *, void *, const void *)>(
        SEAM_ServerNetworkHandler_getPackUploadManager)(server->network, server->sender, identifier, &request->pack_id);
    if (!manager) {
        return;
    }
    u64 size = manager->file.size;
    u32 chunk = manager->chunk_size;
    u32 index = request->chunk_index;
    u64 offset = static_cast<u64>(index) * chunk;
    char path[WT_FS_MAX_PATH];
    WtFsFile file = {};
    if (!size || size > 0x7FFFFFFF || !chunk || chunk > 0x100000 || offset >= size ||
        !server_pack_packets_text(&manager->file.path, path, sizeof(path))) {
        return;
    }
    u32 count = size - offset;
    if (count > chunk) {
        count = chunk;
    }
    ServerFileChunkUploaderView *uploader = static_cast<ServerFileChunkUploaderView *>(manager->uploader);
    u8 *bytes = static_cast<u8 *>(s->host.heap_alloc(count));
    u32 read;
    if (bytes && uploader && wt_fs_open_file(path, 0, &file) && wt_fs_read(&file, offset, bytes, count, &read) &&
        read == count) {
        send_chunk(uploader, &manager->file, index, offset, bytes, count);
    }
    if (file.handle) {
        wt_fs_close_file(&file);
    }
    if (bytes) {
        s->host.heap_free(bytes);
    }
}

int host_pack_upload_install_updates() {
    return hook_install_layer_pair(&update_hook, SEAM_NetworkHandler_update, on_update, 0xE92D4070u, 0xE1A05000u);
}

int host_pack_upload_install() {
    if (hook_install_pair(&response_hook, SEAM_ServerNetworkHandler_handleResourcePackClientResponsePacket, on_response,
                          0xE92D4FF7u, 0xE24DD078u) ||
        hook_install_pair(&builtin_hook, SEAM_HostPack_resourceBuiltinGuard, allow_builtin, 0xE5D00010u, 0xE3500000u) ||
        hook_install_pair(&destroy_hook, SEAM_FileUploadManager_destructPending, on_destroy, 0xE92D41F0u,
                          0xE480106Cu) ||
        hook_install_pair(&manager_lookup_hook, SEAM_PackUploadManager_lookupMapCopy, borrow_upload_map, 0xE28D000C,
                          0xEB102E6A) ||
        hook_install_pair(&manager_existing_hook, SEAM_PackUploadManager_existingMapCopy, copy_owned_upload_map,
                          0xE28D003C, 0xEB102F3F) ||
        hook_install_pair(&upload_hook, SEAM_ResourcePackFileUploadManager_uploadResourcePack, on_upload, 0xE92D4FFF,
                          0xE3530000) ||
        hook_install_pair(&picker_hook, SEAM_SystemFilePicker_pickFile, on_pick_file, 0xE92D43F0, 0xE24DD04C) ||
        hook_install_pair(&request_hook, SEAM_ServerNetworkHandler_handleResourcePackChunkRequestPacket,
                          on_chunk_request, 0xE92D4010, 0xE1A04002)) {
        return -1;
    }
    return 0;
}
