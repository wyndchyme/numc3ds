#include "player_list_native.h"
#include "../../commands/native_types.h"
#include "../../skin/remote_skin_service.h"
#include "../../skin/skin_types.h"
#include "../../hook_manager.h"
#include "../../../diagnostics/network/cape_trace.h"

using ReadStringFn = void (*)(NativeGstdString *, void *);

static int is_skin_length(u32 length) {
    return length == 8192u || length == 16384u;
}

static int has_marker(const char *at, const char *marker) {
    for (u32 i = 0; i < SKIN_CAPE_MARKER_LENGTH; i++) {
        if (at[i] != marker[i]) {
            return 0;
        }
    }
    return 1;
}

/* skin data is 64x32 or 64x64 RGBA, optionally followed by a cape marker and a 64x32 RGBA cape
   (SKIN_CAPE_SELF_MARKER: this is the viewer's own entry, the cape is optional) */
static int skin_split_cape(const char *data, u32 *length, const u8 **cape, int *is_self) {
    u32 total = *length;
    *cape = nullptr;
    *is_self = 0;
    if (is_skin_length(total)) {
        return 1;
    }
    if (total > SKIN_CAPE_MARKER_LENGTH && is_skin_length(total - SKIN_CAPE_MARKER_LENGTH) &&
        has_marker(data + total - SKIN_CAPE_MARKER_LENGTH, SKIN_CAPE_SELF_MARKER)) {
        *length = total - SKIN_CAPE_MARKER_LENGTH;
        *is_self = 1;
        return 1;
    }
    if (total < SKIN_CAPE_MARKER_LENGTH + SKIN_CAPE_RGBA_LENGTH) {
        return 0;
    }
    u32 skin_length = total - SKIN_CAPE_MARKER_LENGTH - SKIN_CAPE_RGBA_LENGTH;
    if (!is_skin_length(skin_length)) {
        return 0;
    }
    if (has_marker(data + skin_length, SKIN_CAPE_SELF_MARKER)) {
        *is_self = 1;
    } else if (!has_marker(data + skin_length, SKIN_CAPE_MARKER)) {
        return 0;
    }
    *length = skin_length;
    *cape = reinterpret_cast<const u8 *>(data + skin_length + SKIN_CAPE_MARKER_LENGTH);
    return 1;
}

[[gnu::used, gnu::noinline]] static void read_skin(NativeGstdString *skin_id, void *stream,
                                                   const NativePlayerListEntry *entry) asm("read_skin");
[[gnu::used, gnu::noinline]] static void read_skin(NativeGstdString *skin_id, void *stream,
                                                   const NativePlayerListEntry *entry) {
    ReadStringFn read_string = reinterpret_cast<ReadStringFn>(SEAM_ReadOnlyBinaryStream_getString);
    read_string(skin_id, stream);
    NativeGstdString skin_data = {};
    read_string(&skin_data, stream);
    const char *pixels;
    u32 length;
    const u8 *cape = nullptr;
    int is_self = 0;
    int skin_ok = native_string_view(&skin_data, &pixels, &length);
    u32 wire_length = skin_ok ? length : 0u;
    skin_ok = skin_ok && skin_split_cape(pixels, &length, &cape, &is_self);
    if (cape || is_self || !skin_ok) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO,
                              diagnostic_player_list_skin(entry->uuid, wire_length, cape != nullptr, skin_ok));
    }
    if (skin_ok) {
        const char *name = nullptr;
        u32 name_length = 0;
        char remote_name[48];
        native_string_view(skin_id, &name, &name_length);
        u32 cape_length = cape ? static_cast<u32>(SKIN_CAPE_RGBA_LENGTH) : 0u;
        if (remote_skin_service_register(entry->uuid, name, reinterpret_cast<const u8 *>(pixels), length, nullptr,
                                         nullptr, 0, cape, cape_length, remote_name, sizeof(remote_name))) {
            if (is_self) {
                remote_skin_service_set_local_cape(cape ? remote_name : nullptr);
            }
            u32 replacement;
            make_str(&replacement, remote_name);
            reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(skin_id, &replacement);
            drop_str(&replacement);
        }
    }
    if (skin_data.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&skin_data);
    }
}

/* PlayerListPacket::read at 0x0033AD10 passes the temporary string in r0 and stream in r1. r8 points to the current
   0x60-byte entry, preserve its native frame */
[[gnu::naked]] static void read_skin_entry() {
    __asm__ volatile("mov r2, r8\nb read_skin\n");
}

int player_list_native_install() {
    return hook_manager_patch_call(SEAM_PlayerListPacket_readSkinCall, 0xEB02FC3Au,
                                   reinterpret_cast<u32>(read_skin_entry));
}
