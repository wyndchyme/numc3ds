#include "crypto.h"
#include "../../util/secure_zero.h"

void sha256_init(Sha256Context *context) {
    if (context) {
        secure_zero(context, sizeof(*context));
        br_sha256_init(context);
    }
}

void sha256_update(Sha256Context *context, const void *data, u32 length) {
    if (context && (data || !length)) {
        br_sha256_update(context, data, length);
    }
}

void sha256_final(Sha256Context *context, u8 output[CRYPTO_SHA256_BYTES]) {
    if (context && output) {
        br_sha256_out(context, output);
    }
}
