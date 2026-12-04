#ifndef NUMC3DS_AUTOMATION_SESSION_CIPHER_H
#define NUMC3DS_AUTOMATION_SESSION_CIPHER_H

#include "../auth/crypto.h"
#include <span>
#include <string_view>

namespace automation {

enum class KeyExchangeResult { Success, InvalidKey, InvalidSalt, Unavailable };

class SessionCipher {
   public:
    SessionCipher() = default;
    ~SessionCipher();
    SessionCipher(const SessionCipher &) = delete;
    SessionCipher &operator=(const SessionCipher &) = delete;

    KeyExchangeResult exchange(std::string_view peer_key, std::string_view salt, std::span<char> public_key);
    bool active() const { return active_; }
    bool encrypt(std::span<u8> bytes);
    bool decrypt(std::span<u8> bytes);
    void reset();

   private:
    Aes256Cfb8Context outgoing_{};
    Aes256Cfb8Context incoming_{};
    bool active_{};
};

}

#endif
