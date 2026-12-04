#include "client_automation_commands.h"
#include "native_output.h"
#include "native_property_bag.h"
#include "../network/automation/automation_client.h"
#include "../state.h"
#include <array>

namespace {

void *local_client() {
    return reinterpret_cast<void *(*)(void *)>(SEAM_MinecraftGame_getClientInstance)(s->host.minecraft_game);
}

}  // namespace

u32 closewebsocket(void *, void *, void *, void *) {
    automation::disconnect_client(local_client());
    return native_command_result_success();
}

u32 getlocalplayername(void *, void *, void *, void *output) {
    void *client = local_client();
    void *level = reinterpret_cast<void *(*)(void *)>(SEAM_ClientInstance_getLevel)(client);
    void *player = level ? reinterpret_cast<void *(*)(void *)>(SEAM_Level_getPrimaryLocalPlayer)(level) : nullptr;
    if (!player) {
        return native_command_output_error(output, "commands.generic.invalidcontext");
    }
    NativeGstdString name;
    reinterpret_cast<void (*)(void *, void *)>(SEAM_CopyEntityName)(&name, player);
    native_bag_set_string(output, "localplayername", reinterpret_cast<const char *>(name.handle));
    native_string_release(&name);
    return native_command_result_success();
}

u32 enableencryption(void *, void *origin, void *input, void *output) {
    const char *peer_key = native_bag_get_string(input, "publicKey");
    const char *salt = native_bag_get_string(input, "salt");
    std::array<char, 161> public_key;
    switch (automation::enable_encryption(origin, peer_key ? peer_key : "", salt ? salt : "", public_key)) {
        case automation::KeyExchangeResult::Success:
            native_bag_set_string(output, "publicKey", public_key.data());
            return native_command_result_success();
        case automation::KeyExchangeResult::InvalidKey:
            return native_command_output_error(output, "commands.generic.encryption.badkey");
        case automation::KeyExchangeResult::InvalidSalt:
            return native_command_output_error(output, "commands.generic.encryption.badsalt");
        case automation::KeyExchangeResult::Unavailable:
            return native_command_output_error(output, "commands.generic.exception");
    }
    __builtin_unreachable();
}
