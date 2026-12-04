#include "player_list_native.h"
#include "../../commands/native_types.h"
#include "../../skin/remote_skin_service.h"
#include "../../hook_manager.h"

using ReadStringFn = void (*)(NativeGstdString *, void *);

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
    if (native_string_view(&skin_data, &pixels, &length) && (length == 8192u || length == 16384u)) {
        const char *name = nullptr;
        u32 name_length = 0;
        char remote_name[48];
        native_string_view(skin_id, &name, &name_length);
        if (remote_skin_service_register(entry->uuid, name, reinterpret_cast<const u8 *>(pixels), length, nullptr,
                                         nullptr, 0, remote_name, sizeof(remote_name))) {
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
