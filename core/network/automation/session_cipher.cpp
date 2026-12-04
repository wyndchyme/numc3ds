#include "session_cipher.h"
#include "../auth/p384.h"
#include "../auth/base64.h"
#include "../../util/secure_zero.h"
#include <array>

namespace automation {
namespace {

struct ExchangeKeys {
    std::array<u8, P384_PRIVATE_BYTES> private_key;
    std::array<u8, P384_SHARED_SECRET_BYTES> secret;
    std::array<u8, CRYPTO_SHA256_BYTES> digest;

    ~ExchangeKeys() {
        secure_zero(this, sizeof(*this));
    }
};

}

SessionCipher::~SessionCipher() {
    reset();
}

KeyExchangeResult SessionCipher::exchange(std::string_view peer_key, std::string_view salt,
                                          std::span<char> public_key) {
    std::array<u8, P384_PUBLIC_BYTES> peer_public;
    if (!p384_public_from_pem(peer_key.data(), peer_key.size(), peer_public.data())) {
        return KeyExchangeResult::InvalidKey;
    }
    ExchangeKeys keys;
    std::array<u8, P384_PUBLIC_BYTES> local_public;
    if (!p384_generate_private(keys.private_key.data()) ||
        !p384_public_from_private(keys.private_key.data(), local_public.data()) ||
        !p384_shared_secret(keys.private_key.data(), peer_public.data(), keys.secret.data())) {
        return KeyExchangeResult::Unavailable;
    }
    std::array<u8, CRYPTO_AES_BLOCK_BYTES> decoded_salt;
    u32 salt_length;
    if (!base64_decode(salt.data(), salt.size(), decoded_salt.data(), decoded_salt.size(), &salt_length) ||
        salt_length != decoded_salt.size()) {
        reset();
        return KeyExchangeResult::InvalidSalt;
    }
    Sha256Context hash;
    sha256_init(&hash);
    sha256_update(&hash, decoded_salt.data(), decoded_salt.size());
    sha256_update(&hash, keys.secret.data(), keys.secret.size());
    sha256_final(&hash, keys.digest.data());
    secure_zero(&hash, sizeof(hash));

    u32 public_key_length;
    if (!p384_public_to_base64(local_public.data(), public_key.data(), public_key.size(), &public_key_length)) {
        return KeyExchangeResult::Unavailable;
    }
    active_ = aes256_cfb8_init(&outgoing_, keys.digest.data(), keys.digest.data()) == CRYPTO_OK &&
              aes256_cfb8_init(&incoming_, keys.digest.data(), keys.digest.data()) == CRYPTO_OK;
    return active_ ? KeyExchangeResult::Success : KeyExchangeResult::Unavailable;
}

bool SessionCipher::encrypt(std::span<u8> bytes) {
    return active_ && aes256_cfb8_encrypt(&outgoing_, bytes.data(), bytes.data(), bytes.size()) == CRYPTO_OK;
}

bool SessionCipher::decrypt(std::span<u8> bytes) {
    return active_ && aes256_cfb8_decrypt(&incoming_, bytes.data(), bytes.data(), bytes.size()) == CRYPTO_OK;
}

void SessionCipher::reset() {
    secure_zero(&outgoing_, sizeof(outgoing_));
    secure_zero(&incoming_, sizeof(incoming_));
    active_ = false;
}

}
