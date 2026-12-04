#include "sound_packets.h"
#include "protocol.h"
#include "../../commands/native_types.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../util/string_util.h"

enum {
    SOUND_PACKET_VTBL_DESTRUCT = 0,
    SOUND_PACKET_VTBL_DELETE = 1,
    SOUND_PACKET_VTBL_WRITE = 4,
    SOUND_PACKET_VTBL_READ = 5,
};

struct NativePlaySoundPacket {
    u32 *vtable;
    u32 flags;
    u32 hash;
    int position[3];
    float volume;
    float pitch;
    NativeGstdString name;
};

struct NativeStopSoundPacket {
    u32 *vtable;
    u32 flags;
    u32 hash;
    u8 all;
    u8 reserved[3];
    NativeGstdString name;
};

static_assert(sizeof(NativePlaySoundPacket) == 0x24, "PlaySoundPacket native ABI");
static_assert(sizeof(NativeStopSoundPacket) == 0x14, "StopSoundPacket native ABI");

constinit static NuMC3DS_Hook factory_hook{};
constinit static u32 play_vtable[7]{};
constinit static u32 stop_vtable[7]{};

static NativeGstdString *packet_name(void *packet) {
    u32 *vtable = *static_cast<u32 **>(packet);
    if (vtable == play_vtable) {
        return &static_cast<NativePlaySoundPacket *>(packet)->name;
    }
    if (vtable == stop_vtable) {
        return &static_cast<NativeStopSoundPacket *>(packet)->name;
    }
    return nullptr;
}

static u32 *packet_hash(void *packet) {
    return *static_cast<u32 **>(packet) == play_vtable ? &static_cast<NativePlaySoundPacket *>(packet)->hash
                                                       : &static_cast<NativeStopSoundPacket *>(packet)->hash;
}

int sound_packet_set_name(void *packet, const char *name) {
    NativeGstdString value = {};
    NativeGstdString *owned;
    if (!packet || !name || !(owned = packet_name(packet))) {
        return 0;
    }
    make_str(&value.handle, name);
    if (!value.handle) {
        return 0;
    }
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(owned, &value);
    drop_str(&value.handle);
    /* the native playback handler consumes a hash, the packet holds the Bedrock name */
    *packet_hash(packet) = reinterpret_cast<u32 (*)(const char *)>(SEAM_StringUtils_hashCode)(name);
    return 1;
}

static void sound_packet_destruct(void *packet) {
    NativeGstdString *name = packet_name(packet);
    if (name && name->handle) {
        drop_str(&name->handle);
        name->handle = 0;
    }
}

static void sound_packet_delete(void *packet) {
    sound_packet_destruct(packet);
    reinterpret_cast<void (*)(void *)>(SEAM_operator_delete)(packet);
}

static void read_name(void *packet, void *stream) {
    NativeGstdString value = {};
    reinterpret_cast<void (*)(void *, void *)>(SEAM_ReadOnlyBinaryStream_getString)(&value, stream);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_StrAssign)(packet_name(packet), &value);
    *packet_hash(packet) = value.handle ? reinterpret_cast<u32 (*)(const char *)>(SEAM_StringUtils_hashCode)(
                                              reinterpret_cast<const char *>(value.handle))
                                        : 0;
    drop_str(&value.handle);
}

static void play_sound_write(NativePlaySoundPacket *packet, void *stream) {
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeString)(stream, &packet->name);
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeBlockPos)(stream, packet->position);
    reinterpret_cast<void (*)(void *, float)>(SEAM_BinaryStream_writeFloatValue)(stream, packet->volume);
    reinterpret_cast<void (*)(void *, float)>(SEAM_BinaryStream_writeFloatValue)(stream, packet->pitch);
}

static void play_sound_read(NativePlaySoundPacket *packet, void *stream) {
    read_name(packet, stream);
    packet->position[0] = reinterpret_cast<int (*)(void *)>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    packet->position[1] =
        static_cast<int>((reinterpret_cast<u32 (*)(void *)>(SEAM_ReadOnlyBinaryStream_getUnsignedVarInt))(stream));
    packet->position[2] = reinterpret_cast<int (*)(void *)>(SEAM_ReadOnlyBinaryStream_readVarInt)(stream);
    packet->volume = reinterpret_cast<float (*)(void *)>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);
    packet->pitch = reinterpret_cast<float (*)(void *)>(SEAM_ReadOnlyBinaryStream_getFloat)(stream);
}

static void stop_sound_write(NativeStopSoundPacket *packet, void *stream) {
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_BinaryStream_writeString)(stream, &packet->name);
    reinterpret_cast<void (*)(void *, u32)>(SEAM_BinaryStream_writeBool)(stream, packet->all);
}

static void stop_sound_read(NativeStopSoundPacket *packet, void *stream) {
    read_name(packet, stream);
    packet->all = reinterpret_cast<u8 (*)(void *)>(SEAM_ReadOnlyBinaryStream_getBool)(stream);
}

static void on_create_packet(void **out, u32 id) {
    if (id != PACKET_PLAY_SOUND && id != PACKET_STOP_SOUND) {
        reinterpret_cast<void (*)(void **, u32)>(factory_hook.trampoline)(out, id);
        return;
    }
    u32 size = id == PACKET_PLAY_SOUND ? sizeof(NativePlaySoundPacket) : sizeof(NativeStopSoundPacket);
    /* same allocation selector and Packet flags as MinecraftPackets::createPacket */
    u8 *packet = reinterpret_cast<u8 *(*)(u32, const void *)>(SEAM_Heap_allocWithSelector)(
        size, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    *out = packet;
    if (!packet) {
        return;
    }
    zero(packet, size);
    *reinterpret_cast<u32 **>(packet) = id == PACKET_PLAY_SOUND ? play_vtable : stop_vtable;
    packet[4] = 2;
    packet[5] = 1;
    make_str(&packet_name(packet)->handle, "");
    if (id == PACKET_PLAY_SOUND) {
        reinterpret_cast<NativePlaySoundPacket *>(packet)->volume = 1.0f;
        reinterpret_cast<NativePlaySoundPacket *>(packet)->pitch = 1.0f;
    }
}

int sound_packets_install() {
    cp(play_vtable, reinterpret_cast<void *>(SEAM_PlaySoundPacket_vtable), sizeof(play_vtable));
    cp(stop_vtable, reinterpret_cast<void *>(SEAM_StopSoundPacket_vtable), sizeof(stop_vtable));
    play_vtable[SOUND_PACKET_VTBL_DESTRUCT] = stop_vtable[SOUND_PACKET_VTBL_DESTRUCT] =
        reinterpret_cast<u32>(sound_packet_destruct);
    play_vtable[SOUND_PACKET_VTBL_DELETE] = stop_vtable[SOUND_PACKET_VTBL_DELETE] =
        reinterpret_cast<u32>(sound_packet_delete);
    play_vtable[SOUND_PACKET_VTBL_WRITE] = reinterpret_cast<u32>(play_sound_write);
    play_vtable[SOUND_PACKET_VTBL_READ] = reinterpret_cast<u32>(play_sound_read);
    stop_vtable[SOUND_PACKET_VTBL_WRITE] = reinterpret_cast<u32>(stop_sound_write);
    stop_vtable[SOUND_PACKET_VTBL_READ] = reinterpret_cast<u32>(stop_sound_read);
    return hook_install_pair(&factory_hook, SEAM_MinecraftPackets_createPacket, on_create_packet, 0xE92D4070u,
                             0xE351005Eu)
               ? -123
               : 0;
}
