#include "../command_chat_service.h"
#include "../native_types.h"
#include "../../internal.h"
#include "../../game_views.h"
#include "../../entity/entity_display_name.h"
#include "player_packet_sender.h"

namespace {

using TextPacketCtor = void (*)(void *, int, const NativeGstdString *, const NativeGstdString *,
                                const NativeStringVector *);

void make_text_packet(void *packet, int type, const NativeGstdString &source, const NativeGstdString &message) {
    const NativeStringVector parameters{};
    reinterpret_cast<TextPacketCtor>(SEAM_TextPacket_ctor)(packet, type, &source, &message, &parameters);
}

void record_message(void *game, const NativeGstdString &sender, const NativeGstdString &receiver,
                    const NativeGstdString &message, const char *type) {
    void *eventing = game ? static_cast<MinecraftGameView *>(game)->eventing : nullptr;
    if (eventing) {
        NativeOwnedString kind(type);
        reinterpret_cast<void (*)(void *, const NativeGstdString *, const NativeGstdString *, const NativeGstdString *,
                                  const NativeGstdString *)>(SEAM_MinecraftEventing_fireEventPlayerMessage)(
            eventing, &sender, &receiver, &message, kind.get());
    }
}

int send_text_packet(void *level, int type, const NativeGstdString &source, const NativeGstdString &message,
                     bool broadcast) {
    if (!level) {
        return 0;
    }
    void *sender = *reinterpret_cast<void **>(static_cast<u8 *>(level) + SEAM_Level_packetSenderOffset);
    if (!sender) {
        return 0;
    }
    u32 packet[8]{};
    make_text_packet(packet, type, source, message);
    const u32 send = broadcast ? SEAM_LoopbackSendBroadcast : SEAM_LoopbackSend;
    reinterpret_cast<void (*)(void *, const void *)>(send)(sender, packet);
    reinterpret_cast<PacketDtor>(SEAM_TextPacket_dtor)(packet);
    return 1;
}

}  // namespace

int command_chat_announcement(void *game, void *level, const NativeGstdString &sender,
                              const NativeGstdString &message) {
    NativeOwnedString key("chat.type.announcement"), rendered;
    NativeGstdString values[] = {sender, message};
    NativeStringVector arguments{values, values + 2, values + 2};
    reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_Localization_get)(rendered.out(), key.get(),
                                                                                          &arguments);
    if (!send_text_packet(level, 7, sender, *rendered.get(), false)) {
        return 0;
    }
    NativeOwnedString receiver;
    record_message(game, sender, *receiver.get(), *rendered.get(), "say");
    return 1;
}

int command_chat_whisper(void *game, void *player, const NativeGstdString &sender, const NativeGstdString &message) {
    constexpr unsigned player_is_local_slot = 0x548u / sizeof(void *);
    auto **methods = *static_cast<void ***>(player);
    if (reinterpret_cast<int (*)(void *)>(methods[player_is_local_slot])(player)) {
        void *client = reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(game);
        void *gui = client ? reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getGui)(client) : nullptr;
        if (!gui) {
            return 0;
        }
        reinterpret_cast<void (*)(void *, const NativeGstdString *, const NativeGstdString *)>(
            SEAM_GuiData_displayWhisperMessage)(gui, &sender, &message);
    } else {
        u32 packet[8]{};
        make_text_packet(packet, 6, sender, message);
        const int sent = command_packet_send_to_player(player, packet);
        reinterpret_cast<PacketDtor>(SEAM_TextPacket_dtor)(packet);
        if (!sent) {
            return 0;
        }
    }
    NativeOwnedString receiver;
    entity_display_name(receiver.out(), player);
    record_message(game, sender, *receiver.get(), message, "tell");
    return 1;
}

int command_chat_emote(void *level, const NativeGstdString &sender, const NativeGstdString &action) {
    NativeOwnedString rendered, space(" "), source;
    reinterpret_cast<void (*)(void *, const char *, const void *)>(SEAM_gstd_string_concat)(rendered.out(), "* ",
                                                                                            &sender);
    native_string_append(rendered.get(), space.get());
    native_string_append(rendered.get(), &action);
    return send_text_packet(level, 1, *source.get(), *rendered.get(), true);
}
