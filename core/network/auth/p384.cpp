#include "p384.h"
#include "bearssl.h"
#include "base64.h"
#include "../platform/ssl_entropy.h"
#include <array>

extern "C" {
uint32_t br_i31_add(uint32_t *a, const uint32_t *b, uint32_t ctl);
uint32_t br_i31_sub(uint32_t *a, const uint32_t *b, uint32_t ctl);
uint32_t br_i31_decode_mod(uint32_t *x, const void *src, size_t len, const uint32_t *m);
void br_i31_encode(void *dst, size_t len, const uint32_t *x);
void br_i31_montymul(uint32_t *d, const uint32_t *x, const uint32_t *y, const uint32_t *m, uint32_t m0i);
void br_i31_to_monty(uint32_t *x, const uint32_t *m);
void br_i31_from_monty(uint32_t *x, const uint32_t *m, uint32_t m0i);
void br_i31_modpow(uint32_t *x, const unsigned char *e, size_t elen, const uint32_t *m, uint32_t m0i, uint32_t *t1,
                   uint32_t *t2);
}

static constexpr u8 spki_prefix[] = {
    0x30u, 0x76u, 0x30u, 0x10u, 0x06u, 0x07u, 0x2au, 0x86u, 0x48u, 0xceu, 0x3du, 0x02u,
    0x01u, 0x06u, 0x05u, 0x2bu, 0x81u, 0x04u, 0x00u, 0x22u, 0x03u, 0x62u, 0x00u,
};

static bool p384_expand_compressed(const u8 *point, u8 public_key[P384_PUBLIC_BYTES]) {
    // BearSSL's i31 representation of the P-384 prime and Montgomery curve constant
    static constexpr uint32_t prime[] = {
        0x18c,      0x7fffffff, 1,          0,          0x7ffffff8, 0x7fffffef, 0x7fffffff,
        0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff, 0xfff,
    };
    static constexpr uint32_t curve_b[] = {
        0x18c,      0x6e666840, 0x070d0392, 0x5d810231, 0x7651d50c, 0x17e218d6, 0x1b192002,
        0x44efe441, 0x3a524e2b, 0x2719ba5f, 0x41f02209, 0x36c5643e, 0x5813effe, 0x8a5,
    };
    static constexpr u8 square_root_exponent[] = {
        0x3f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
        0xbf, 0xff, 0xff, 0xff, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00,
    };
    constexpr unsigned field_bytes = P384_PRIVATE_BYTES;
    constexpr uint32_t montgomery_inverse = 1;
    std::array<uint32_t, std::size(prime)> x{}, rhs{}, scratch{}, y{};
    if ((point[0] != 2 && point[0] != 3) || !br_i31_decode_mod(x.data(), point + 1, field_bytes, prime)) {
        return false;
    }
    br_i31_to_monty(x.data(), prime);
    br_i31_montymul(scratch.data(), x.data(), x.data(), prime, montgomery_inverse);
    br_i31_montymul(rhs.data(), scratch.data(), x.data(), prime, montgomery_inverse);
    for (unsigned index = 0; index < 3; index++) {
        br_i31_add(rhs.data(), prime, br_i31_sub(rhs.data(), x.data(), 1));
    }
    br_i31_add(rhs.data(), curve_b, 1);
    br_i31_sub(rhs.data(), prime, 1 ^ br_i31_sub(rhs.data(), prime, 0));
    br_i31_from_monty(rhs.data(), prime, montgomery_inverse);
    y = rhs;
    br_i31_modpow(y.data(), square_root_exponent, sizeof(square_root_exponent), prime, montgomery_inverse, x.data(),
                  scratch.data());
    x = y;
    br_i31_to_monty(x.data(), prime);
    br_i31_montymul(scratch.data(), x.data(), y.data(), prime, montgomery_inverse);
    if (scratch != rhs) {
        return false;
    }
    if ((y[1] & 1u) != (point[0] & 1u)) {
        for (unsigned index = 0; index < std::size(prime); index++) {
            x[index] = prime[index];
        }
        br_i31_sub(x.data(), y.data(), 1);
        y = x;
    }
    public_key[0] = 4;
    cp(public_key + 1, point + 1, field_bytes);
    br_i31_encode(public_key + 1 + field_bytes, field_bytes, y.data());
    return true;
}

static int p384_private_valid(const u8 private_key[P384_PRIVATE_BYTES]) {
    static const u8 order[P384_PRIVATE_BYTES] = {
        0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
        0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xc7u, 0x63u, 0x4du, 0x81u, 0xf4u, 0x37u, 0x2du, 0xdfu,
        0x58u, 0x1au, 0x0du, 0xb2u, 0x48u, 0xb0u, 0xa7u, 0x7au, 0xecu, 0xecu, 0x19u, 0x6au, 0xccu, 0xc5u, 0x29u, 0x73u};
    int nonzero = 0;
    for (u32 index = 0; index < P384_PRIVATE_BYTES; index++) {
        if (private_key[index]) {
            nonzero = 1;
        }
    }
    if (!nonzero) {
        return 0;
    }
    for (u32 index = 0; index < P384_PRIVATE_BYTES; index++) {
        if (private_key[index] != order[index]) {
            return private_key[index] < order[index];
        }
    }
    return 0;
}

int p384_generate_private(u8 private_key[P384_PRIVATE_BYTES]) {
    if (!private_key) {
        return 0;
    }
    for (u32 attempts = 0; attempts < 32; attempts++) {
        if (!ssl_entropy_fill(private_key, P384_PRIVATE_BYTES)) {
            return 0;
        }
        if (p384_private_valid(private_key)) {
            return 1;
        }
    }
    return 0;
}

int p384_public_from_private(const u8 private_key[P384_PRIVATE_BYTES], u8 public_key[P384_PUBLIC_BYTES]) {
    if (!private_key || !public_key || !p384_private_valid(private_key)) {
        return 0;
    }
    return br_ec_prime_i31.mulgen(public_key, private_key, P384_PRIVATE_BYTES, BR_EC_secp384r1) == P384_PUBLIC_BYTES;
}

int p384_shared_secret(const u8 private_key[P384_PRIVATE_BYTES], const u8 peer_public_key[P384_PUBLIC_BYTES],
                       u8 shared_secret[P384_SHARED_SECRET_BYTES]) {
    u8 point[P384_PUBLIC_BYTES];
    if (!private_key || !peer_public_key || !shared_secret || !p384_private_valid(private_key)) {
        return 0;
    }
    cp(point, peer_public_key, sizeof(point));
    if (!br_ec_prime_i31.mul(point, P384_PUBLIC_BYTES, private_key, P384_PRIVATE_BYTES, BR_EC_secp384r1)) {
        return 0;
    }
    cp(shared_secret, point + 1, P384_SHARED_SECRET_BYTES);
    return 1;
}

static int p384_base64_value(char value) {
    if (value >= 'A' && value <= 'Z') {
        return value - 'A';
    }
    if (value >= 'a' && value <= 'z') {
        return value - 'a' + 26;
    }
    if (value >= '0' && value <= '9') {
        return value - '0' + 52;
    }
    if (value == '+') {
        return 62;
    }
    if (value == '/') {
        return 63;
    }
    return -1;
}

static int p384_match(const char *text, u32 length, u32 *offset, const char *expected) {
    u32 index = 0;
    if (!text || !offset || !expected || *offset > length) {
        return 0;
    }
    while (expected[index]) {
        if (*offset + index >= length || text[*offset + index] != expected[index]) {
            return 0;
        }
        ++index;
    }
    *offset += index;
    return 1;
}

int p384_public_from_pem(const char *pem, u32 pem_length, u8 public_key[P384_PUBLIC_BYTES]) {
    static const char begin[] = "-----BEGIN PUBLIC KEY-----";
    static const char end[] = "-----END PUBLIC KEY-----";
    u8 der[P384_PUBLIC_DER_BYTES];
    u32 offset = 0;
    u32 output = 0;
    u32 quartet = 0;
    u32 values = 0;
    int has_pem_armor = 0;
    int ended = 0;
    if (!pem || !pem_length || !public_key) {
        return 0;
    }
    while (offset < pem_length &&
           (pem[offset] == ' ' || pem[offset] == '\r' || pem[offset] == '\n' || pem[offset] == '\t')) {
        ++offset;
    }
    if (p384_match(pem, pem_length, &offset, begin)) {
        has_pem_armor = 1;
        while (offset < pem_length && (pem[offset] == '\r' || pem[offset] == '\n')) {
            ++offset;
        }
    }
    while (offset < pem_length) {
        char value = pem[offset++];
        if (value == '\r' || value == '\n' || value == ' ' || value == '\t') {
            continue;
        }
        if (has_pem_armor && value == '-') {
            --offset;
            break;
        }
        if (ended) {
            return 0;
        }
        if (value == '=') {
            if (values < 2u) {
                return 0;
            }
            ended = 1;
            quartet <<= 6;
            ++values;
        } else {
            int decoded = p384_base64_value(value);
            if (decoded < 0) {
                return 0;
            }
            quartet = (quartet << 6) | static_cast<u32>(decoded);
            ++values;
        }
        if (values == 4u) {
            if (output >= sizeof(der)) {
                return 0;
            }
            der[output++] = static_cast<u8>(quartet >> 16);
            if (!ended) {
                if (output >= sizeof(der)) {
                    return 0;
                }
                der[output++] = static_cast<u8>(quartet >> 8);
                if (value != '=') {
                    if (output >= sizeof(der)) {
                        return 0;
                    }
                    der[output++] = static_cast<u8>(quartet);
                }
            }
            quartet = 0;
            values = 0;
        }
    }
    if (values) {
        return 0;
    }
    if (has_pem_armor && !p384_match(pem, pem_length, &offset, end)) {
        return 0;
    }
    const bool compressed = output == sizeof(spki_prefix) + 1 + P384_PRIVATE_BYTES;
    if (output != sizeof(der) && !compressed) {
        return 0;
    }
    while (offset < pem_length &&
           (pem[offset] == ' ' || pem[offset] == '\r' || pem[offset] == '\n' || pem[offset] == '\t')) {
        ++offset;
    }
    if (offset != pem_length) {
        return 0;
    }
    for (u32 index = 0; index < sizeof(spki_prefix); index++) {
        const u8 expected = compressed && index == 1 ? 0x46 : compressed && index == 21 ? 0x32 : spki_prefix[index];
        if (der[index] != expected) {
            return 0;
        }
    }
    if (compressed) {
        return p384_expand_compressed(der + sizeof(spki_prefix), public_key);
    }
    if (der[sizeof(spki_prefix)] != 0x04u) {
        return 0;
    }
    for (u32 index = 0; index < P384_PUBLIC_BYTES; index++) {
        public_key[index] = der[sizeof(spki_prefix) + index];
    }
    return 1;
}

int p384_public_to_base64(const u8 public_key[P384_PUBLIC_BYTES], char *output, u32 capacity, u32 *length) {
    if (!public_key || public_key[0] != 4) {
        return 0;
    }
    u8 der[P384_PUBLIC_DER_BYTES];
    __builtin_memcpy(der, spki_prefix, sizeof(spki_prefix));
    __builtin_memcpy(der + sizeof(spki_prefix), public_key, P384_PUBLIC_BYTES);
    return base64_encode(der, sizeof(der), output, capacity, length);
}

int p384_sign_sha384(const u8 private_key[P384_PRIVATE_BYTES], const u8 digest[P384_DIGEST_BYTES],
                     u8 signature[P384_SIGNATURE_BYTES]) {
    br_ec_private_key key;
    if (!private_key || !digest || !signature) {
        return 0;
    }
    key.curve = BR_EC_secp384r1;
    key.x = const_cast<u8 *>(private_key);
    key.xlen = P384_PRIVATE_BYTES;
    return br_ecdsa_i31_sign_raw(&br_ec_prime_i31, &br_sha384_vtable, digest, &key, signature) == P384_SIGNATURE_BYTES;
}

int p384_verify_sha384(const u8 public_key[P384_PUBLIC_BYTES], const u8 digest[P384_DIGEST_BYTES],
                       const u8 signature[P384_SIGNATURE_BYTES]) {
    br_ec_public_key key;
    if (!public_key || !digest || !signature) {
        return 0;
    }
    key.curve = BR_EC_secp384r1;
    key.q = const_cast<u8 *>(public_key);
    key.qlen = P384_PUBLIC_BYTES;
    return br_ecdsa_i31_vrfy_raw(&br_ec_prime_i31, digest, P384_DIGEST_BYTES, &key, signature, P384_SIGNATURE_BYTES) !=
           0;
}

int p384_sha384(const void *input, u32 input_length, u8 digest[P384_DIGEST_BYTES]) {
    br_sha384_context context;
    if ((!input && input_length) || !digest) {
        return 0;
    }
    br_sha384_init(&context);
    br_sha384_update(&context, input, input_length);
    br_sha384_out(&context, digest);
    return 1;
}
