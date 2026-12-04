#include "resource_pack_compat.h"

#include "../../commands/native_types.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../rt.h"
#include "../../resourcepack/server_pack_session.h"
#include "../../resourcepack/server_pack_keys.h"

enum {
    CLIENT_HANDLER_VTBL_PACK_INFO = 89,
    CLIENT_HANDLER_VTBL_PACK_CHUNK = 90,
};

using ReadUnsignedInt64Fn = u64 (*)(void *);
using ReadStringFn = void (*)(NativeGstdString *, void *);
using GstdDtorFn = void (*)(void *);

constinit static NuMC3DS_Hook resource_packs_info_hook{};
constinit static NuMC3DS_Hook resource_packs_stack_hook{};
constinit static NuMC3DS_Hook resource_packs_read_hook{};
constinit static NuMC3DS_Hook resource_pack_data_info_hook{};
constinit static NuMC3DS_Hook resource_pack_chunk_hook{};
constinit static int invalid_pack_info_keys{};

static void on_resource_packs_info(void *handler, void *, void *packet) {
    server_pack_session_offer(handler, packet, invalid_pack_info_keys);
    invalid_pack_info_keys = 0;
}

static void on_resource_packs_stack(void *handler, void *identifier, void *packet) {
    if (!server_pack_session_stack(handler, packet)) {
        reinterpret_cast<void (*)(void *, void *, void *)>(resource_packs_stack_hook.trampoline)(handler, identifier,
                                                                                                 packet);
    }
}

static void on_resource_packs_read(void *packet, void *stream) {
    invalid_pack_info_keys = 0;
    server_pack_keys_begin();
    reinterpret_cast<void (*)(void *, void *)>(resource_packs_read_hook.trampoline)(packet, stream);
    invalid_pack_info_keys = !server_pack_keys_finish();
}

static void on_pack_data_info_handle(void *packet, void *identifier, void *handler) {
    void *callback = (*static_cast<void ***>(handler))[CLIENT_HANDLER_VTBL_PACK_INFO];
    if (callback == reinterpret_cast<void *>(SEAM_ClientNetworkHandler_handleResourcePackDataInfoPacketDefault)) {
        server_pack_session_data_info(handler, packet);
        return;
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(resource_pack_data_info_hook.trampoline)(packet, identifier,
                                                                                                handler);
}

static void on_pack_chunk_handle(void *packet, void *identifier, void *handler) {
    void *callback = (*static_cast<void ***>(handler))[CLIENT_HANDLER_VTBL_PACK_CHUNK];
    if (callback == reinterpret_cast<void *>(SEAM_ClientNetworkHandler_handleResourcePackChunkDataPacket)) {
        server_pack_session_chunk(handler, packet);
        return;
    }
    reinterpret_cast<void (*)(void *, void *, void *)>(resource_pack_chunk_hook.trampoline)(packet, identifier,
                                                                                            handler);
}

static u64 read_pack_size(void *stream) {
    u64 value = reinterpret_cast<ReadUnsignedInt64Fn>(SEAM_ReadOnlyBinaryStream_getUnsignedInt64)(stream);
    NativeGstdString content_key = {};
    reinterpret_cast<ReadStringFn>(SEAM_ReadOnlyBinaryStream_getString)(&content_key, stream);
    server_pack_keys_content(&content_key);
    if (content_key.handle) {
        reinterpret_cast<GstdDtorFn>(SEAM_StrDtor)(&content_key);
    }
    return value;
}

static void read_pack_string(NativeGstdString *output, void *stream) {
    reinterpret_cast<ReadStringFn>(SEAM_ReadOnlyBinaryStream_getString)(output, stream);
    server_pack_keys_string(output);
}

int resource_pack_compat_install() {
    if (hook_install_pair(&resource_packs_read_hook, SEAM_ResourcePacksInfoPacket_read, on_resource_packs_read,
                          0xE92D4FF3u, 0xE24DD034u) ||
        hook_install_pair(&resource_pack_data_info_hook, SEAM_ResourcePackDataInfoPacket_handle,
                          on_pack_data_info_handle, 0xE1A03002u, 0xE1A02000u) ||
        hook_install_pair(&resource_pack_chunk_hook, SEAM_ResourcePackChunkDataPacket_handle, on_pack_chunk_handle,
                          0xE1A03002u, 0xE1A02000u)) {
        return -85;
    }
    if (hook_manager_patch_call(SEAM_ResourcePacksInfoPacket_read_resourceIdCall, 0xEBFE3B9Du,
                                reinterpret_cast<u32>(read_pack_string)) ||
        hook_manager_patch_call(SEAM_ResourcePacksInfoPacket_read_resourceVersionCall, 0xEBFE3B9Au,
                                reinterpret_cast<u32>(read_pack_string)) ||
        hook_manager_patch_call(SEAM_ResourcePacksInfoPacket_read_resourceSizeCall, 0xEBFE3AEEu,
                                reinterpret_cast<u32>(read_pack_size)) ||
        hook_manager_patch_call(SEAM_ResourcePacksInfoPacket_read_behaviorIdCall, 0xEBFE3B4Du,
                                reinterpret_cast<u32>(read_pack_string)) ||
        hook_manager_patch_call(SEAM_ResourcePacksInfoPacket_read_behaviorVersionCall, 0xEBFE3B4Au,
                                reinterpret_cast<u32>(read_pack_string)) ||
        hook_manager_patch_call(SEAM_ResourcePacksInfoPacket_read_behaviorSizeCall, 0xEBFE3A9Eu,
                                reinterpret_cast<u32>(read_pack_size))) {
        return -81;
    }

    zero(&resource_packs_info_hook, sizeof(resource_packs_info_hook));
    resource_packs_info_hook.target = SEAM_ClientNetworkHandler_handleResourcePacksInfoPacket;
    resource_packs_info_hook.replacement = reinterpret_cast<u32>(on_resource_packs_info);
    resource_packs_info_hook.expected[0] = 0xE92D4010u;
    resource_packs_info_hook.expected[1] = 0xE1A04000u;
    if (s->host.install_hook(&resource_packs_info_hook)) {
        return -83;
    }

    zero(&resource_packs_stack_hook, sizeof(resource_packs_stack_hook));
    resource_packs_stack_hook.target = SEAM_ClientNetworkHandler_handleResourcePacksStackPacket;
    resource_packs_stack_hook.replacement = reinterpret_cast<u32>(on_resource_packs_stack);
    resource_packs_stack_hook.expected[0] = 0xE92D47F0u;
    resource_packs_stack_hook.expected[1] = 0xE1A05000u;
    if (s->host.install_hook(&resource_packs_stack_hook)) {
        return -84;
    }

    return 0;
}
