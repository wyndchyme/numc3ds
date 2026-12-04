#include "../../seams.h"
#include "../command_packets.h"
#include "../../internal.h"
#include "../../network/protocol/sound_packets.h"
#include "player_packet_sender.h"

using PacketFactoryFn = void (*)(void **, unsigned);

enum {
    PLAY_SOUND_PACKET_ID = 0x57,
    STOP_SOUND_PACKET_ID = 0x58,
    SET_TITLE_PACKET_ID = 0x59,
    PLAY_SOUND_PACKET_X_OFFSET = 0x0c,
    PLAY_SOUND_PACKET_Y_OFFSET = 0x10,
    PLAY_SOUND_PACKET_Z_OFFSET = 0x14,
    PLAY_SOUND_PACKET_VOLUME_OFFSET = 0x18,
    PLAY_SOUND_PACKET_PITCH_OFFSET = 0x1c,
    STOP_SOUND_PACKET_ALL_OFFSET = 0x0c,
    SET_TITLE_PACKET_ACTION_OFFSET = 0x08,
    SET_TITLE_PACKET_TEXT_OFFSET = 0x0c,
    SET_TITLE_PACKET_FADE_IN_OFFSET = 0x10,
    SET_TITLE_PACKET_STAY_OFFSET = 0x14,
    SET_TITLE_PACKET_FADE_OUT_OFFSET = 0x18
};

int command_packet_stop_sound(void *player, const char *sound) {
    void *packet = nullptr;
    int all = !sound || !*sound;
    if (!player) {
        return 0;
    }
    reinterpret_cast<PacketFactoryFn>(SEAM_MinecraftPackets_createPacket)(&packet, STOP_SOUND_PACKET_ID);
    if (!packet) {
        return 0;
    }
    if (!sound_packet_set_name(packet, all ? "" : sound)) {
        release_obj(packet);
        return 0;
    }
    *static_cast<u8 *>(static_cast<u8 *>(packet) + STOP_SOUND_PACKET_ALL_OFFSET) = static_cast<u8>(all ? 1 : 0);
    int result = command_packet_send_to_player(player, packet);
    release_obj(packet);
    return result;
}

int command_packet_play_sound(void *player, const char *sound, const float position[3], float volume, float pitch) {
    void *packet = nullptr;
    if (!player || !sound || !position) {
        return 0;
    }
    reinterpret_cast<PacketFactoryFn>(SEAM_MinecraftPackets_createPacket)(&packet, PLAY_SOUND_PACKET_ID);
    if (!packet) {
        return 0;
    }
    if (!sound_packet_set_name(packet, sound)) {
        release_obj(packet);
        return 0;
    }
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + PLAY_SOUND_PACKET_X_OFFSET) =
        static_cast<int>(position[0] * 8.0f);
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + PLAY_SOUND_PACKET_Y_OFFSET) =
        static_cast<int>(position[1] * 8.0f);
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + PLAY_SOUND_PACKET_Z_OFFSET) =
        static_cast<int>(position[2] * 8.0f);
    *reinterpret_cast<float *>(static_cast<u8 *>(packet) + PLAY_SOUND_PACKET_VOLUME_OFFSET) = volume;
    *reinterpret_cast<float *>(static_cast<u8 *>(packet) + PLAY_SOUND_PACKET_PITCH_OFFSET) = pitch;
    int result = command_packet_send_to_player(player, packet);
    release_obj(packet);
    return result;
}

int command_packet_set_title(void *player, const char *operation, const char *text, int fade_in, int stay,
                             int fade_out) {
    void *packet = nullptr;
    int action;
    u32 title = 0;
    if (!player || !operation) {
        return 0;
    }
    if (streq(operation, "clear")) {
        action = 0;
    } else if (streq(operation, "reset")) {
        action = 1;
    } else if (streq(operation, "title")) {
        action = 2;
    } else if (streq(operation, "subtitle")) {
        action = 3;
    } else if (streq(operation, "actionbar")) {
        action = 4;
    } else if (streq(operation, "times")) {
        action = 5;
    } else {
        return 0;
    }
    reinterpret_cast<PacketFactoryFn>(SEAM_MinecraftPackets_createPacket)(&packet, SET_TITLE_PACKET_ID);
    if (!packet) {
        return 0;
    }
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + SET_TITLE_PACKET_ACTION_OFFSET) = action;
    if (text) {
        make_str(&title, text);
        reinterpret_cast<StrAssign>(SEAM_StrAssign)(static_cast<u8 *>(packet) + SET_TITLE_PACKET_TEXT_OFFSET, &title);
        drop_str(&title);
    }
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + SET_TITLE_PACKET_FADE_IN_OFFSET) = fade_in;
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + SET_TITLE_PACKET_STAY_OFFSET) = stay;
    *reinterpret_cast<int *>(static_cast<u8 *>(packet) + SET_TITLE_PACKET_FADE_OUT_OFFSET) = fade_out;
    int result = command_packet_send_to_player(player, packet);
    reinterpret_cast<PacketDtor>(SEAM_SetTitlePacket_dtor)(packet);
    return result;
}

int command_packet_broadcast_time(void *level, int time) {
    u32 packet[3];
    if (!level) {
        return 0;
    }
    void *sender = *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset);
    if (!sender || !*static_cast<void ***>(sender)) {
        return 0;
    }
    packet[0] = SEAM_SetTimePacket_vtable;
    packet[1] = 0x00000102u;
    packet[2] = static_cast<u32>(time);
    reinterpret_cast<void (*)(void *, const void *)>(
        (*static_cast<void ***>(sender))[SEAM_LoopbackPacketSender_sendVtableOffset / sizeof(void *)])(sender, packet);
    return 1;
}

int command_packet_broadcast_world_spawn(void *source, const int position[3]) {
    u32 packet[8];
    if (!source || !position) {
        return 0;
    }
    void *dimension = reinterpret_cast<void *(*)(void *)>(SEAM_BlockSource_getDimension)(source);
    void **vtable = dimension ? *static_cast<void ***>(dimension) : nullptr;
    if (!vtable || !vtable[SEAM_Dimension_broadcastPacketVtableOffset / sizeof(void *)]) {
        return 0;
    }
    zero(packet, sizeof(packet));
    packet[0] = SEAM_SetSpawnPositionPacket_vtable;
    packet[1] = 0x00000102u;
    packet[2] = static_cast<u32>(position[0]);
    packet[3] = static_cast<u32>(position[1]);
    packet[4] = static_cast<u32>(position[2]);
    packet[5] = 1;
    reinterpret_cast<void (*)(void *, const void *, int)>(
        vtable[SEAM_Dimension_broadcastPacketVtableOffset / sizeof(void *)])(dimension, packet, 0);
    return 1;
}

int command_packet_broadcast_difficulty(void *level, int difficulty) {
    u32 packet[3];
    if (!level || difficulty < 0 || difficulty > 3) {
        return 0;
    }
    void *sender = *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset);
    if (!sender || !*static_cast<void ***>(sender)) {
        return 0;
    }
    packet[0] = SEAM_SetDifficultyPacket_vtable;
    packet[1] = 0x00000102u;
    packet[2] = static_cast<u32>(difficulty);
    reinterpret_cast<void (*)(void *, const void *)>(
        (*static_cast<void ***>(sender))[SEAM_LoopbackPacketSender_sendVtableOffset / sizeof(void *)])(sender, packet);
    return 1;
}

int command_packet_broadcast_gamerule_bool(void *level, const char *name, int value) {
    u32 packet[6];
    u32 named_rule[3];
    u32 str_obj = 0;
    u32 scratch = 0;
    if (!level || !name) {
        return 0;
    }
    void *sender = *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset);
    if (!sender || !*static_cast<void ***>(sender)) {
        return 0;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&str_obj, name, &scratch);
    if (!str_obj) {
        return 0;
    }
    named_rule[0] = str_obj;
    named_rule[1] = 0x00010000u;
    named_rule[2] = static_cast<u32>(value ? 1 : 0);
    packet[0] = SEAM_GameRulesChangedPacket_vtable;
    packet[1] = 0x00000102u;
    packet[2] = reinterpret_cast<u32>(&named_rule[0]);
    packet[3] = reinterpret_cast<u32>(&named_rule[3]);
    packet[4] = reinterpret_cast<u32>(&named_rule[3]);
    packet[5] = 0;
    reinterpret_cast<void (*)(void *, const void *)>(
        (*static_cast<void ***>(sender))[SEAM_LoopbackPacketSender_sendVtableOffset / sizeof(void *)])(sender, packet);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&str_obj);
    return 1;
}

int command_packet_broadcast_gamerule_int(void *level, const char *name, int value) {
    u32 packet[6];
    u32 named_rule[3];
    u32 str_obj = 0;
    u32 scratch = 0;
    if (!level || !name) {
        return 0;
    }
    void *sender = *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset);
    if (!sender || !*static_cast<void ***>(sender)) {
        return 0;
    }
    reinterpret_cast<StrCtor>(SEAM_StrCtor)(&str_obj, name, &scratch);
    if (!str_obj) {
        return 0;
    }
    named_rule[0] = str_obj;
    named_rule[1] = 0x00020000u;
    named_rule[2] = static_cast<u32>(value);
    packet[0] = SEAM_GameRulesChangedPacket_vtable;
    packet[1] = 0x00000102u;
    packet[2] = reinterpret_cast<u32>(&named_rule[0]);
    packet[3] = reinterpret_cast<u32>(&named_rule[3]);
    packet[4] = reinterpret_cast<u32>(&named_rule[3]);
    packet[5] = 0;
    reinterpret_cast<void (*)(void *, const void *)>(
        (*static_cast<void ***>(sender))[SEAM_LoopbackPacketSender_sendVtableOffset / sizeof(void *)])(sender, packet);
    reinterpret_cast<StrDtor>(SEAM_StrDtor)(&str_obj);
    return 1;
}
