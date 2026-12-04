#include "network/protocol/native_packet_views.h"
#include "../../../diagnostics/network/auth_trace.h"
#include "../../seams.h"
#include "login_request.h"
#include "../protocol/protocol.h"
#include "../../hook_manager.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"

constinit static NuMC3DS_Hook read_hook{};

static void on_login_read(void *packet, void *stream) {
    NativeGstdString request = {};
    const char *bytes;
    u32 length;
    LoginIdentity *identity = nullptr;
    u32 protocol = reinterpret_cast<u32 (*)(void *)>(SEAM_ReadOnlyBinaryStream_getSignedBigEndianInt)(stream);
    static_cast<NativeLoginPacketView *>(packet)->protocol = protocol;
    if (protocol == PROTOCOL_VERSION) {
        static_cast<NativeLoginPacketView *>(packet)->client_sub_id =
            reinterpret_cast<u8 (*)(void *)>(SEAM_ReadOnlyBinaryStream_getByte)(stream);
        reinterpret_cast<void (*)(void *, void *)>(SEAM_ReadOnlyBinaryStream_getString)(&request, stream);
        if (native_string_view(&request, &bytes, &length) && length <= MAX_BATCH_BYTES) {
            identity = static_cast<LoginIdentity *>(s->host.heap_alloc(sizeof(*identity)));
            if (identity && !login_request_read(bytes, length, identity)) {
                s->host.heap_free(identity);
                identity = nullptr;
            }
        }
    }
    void *previous = static_cast<NativeLoginPacketView *>(packet)->connection_request;
    static_cast<NativeLoginPacketView *>(packet)->connection_request = identity;
    if (previous) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&static_cast<LoginIdentity *>(previous)->skin_id);
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&static_cast<LoginIdentity *>(previous)->player_name);
        reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(previous);
    }
    if (request.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&request);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_login_reader_event(identity ? "accepted" : "rejected", protocol));
}

int login_reader_install() {
    return hook_install_pair(&read_hook, SEAM_LoginPacket_read, on_login_read, 0xE92D4030u, 0xE1A04000u);
}
