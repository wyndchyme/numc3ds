#include "player_list_native.h"
#include "../../commands/native_types.h"
#include "../../skin/remote_skin_service.h"
#include "../../skin/skin_types.h"
#include "../../hook_manager.h"

using ReadStringFn = void (*)(NativeGstdString *, void *);

/* skin data is 64x32 or 64x64 RGBA, optionally followed by SKIN_CAPE_MARKER and a 64x32 RGBA cape */
static int skin_split_cape(const char *data, u32 *length, const u8 **cape) {
    u32 total = *length;
    *cape = nullptr;
    if (total == 8192u || total == 16384u) {
        return 1;
    }
    u32 skin_length = total - SKIN_CAPE_MARKER_LENGTH - SKIN_CAPE_RGBA_LENGTH;
    if (total < SKIN_CAPE_MARKER_LENGTH + SKIN_CAPE_RGBA_LENGTH || (skin_length != 8192u && skin_length != 16384u)) {
        return 0;
    }
    for (u32 i = 0; i < SKIN_CAPE_MARKER_LENGTH; i++) {
        if (data[skin_length + i] != SKIN_CAPE_MARKER[i]) {
            return 0;
        }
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
    if (native_string_view(&skin_data, &pixels, &length) && skin_split_cape(pixels, &length, &cape)) {
        const char *name = nullptr;
        u32 name_length = 0;
        char remote_name[48];
        native_string_view(skin_id, &name, &name_length);
        if (remote_skin_service_register(entry->uuid, name, reinterpret_cast<const u8 *>(pixels), length, nullptr,
                                         nullptr, 0, cape, cape ? SKIN_CAPE_RGBA_LENGTH : 0u, remote_name,
                                         sizeof(remote_name))) {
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
