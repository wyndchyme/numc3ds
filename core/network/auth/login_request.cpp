#include "login_request.h"
#include "../../util/native_json.h"
#include "connection_request.h"
#include "../peers/peer_capabilities.h"
#include "../../skin/remote_skin_service.h"
#include "../../state.h"

static int uuid_read(const char *text, u8 uuid[16]) {
    u32 digit = 0;
    if (text_len(text) != 36u) {
        return 0;
    }
    zero(uuid, 16);
    for (u32 i = 0; i < 36; i++) {
        char c = text[i];
        int value;
        if (i == 8u || i == 13u || i == 18u || i == 23u) {
            if (c != '-') {
                return 0;
            }
            continue;
        }
        if (c >= '0' && c <= '9') {
            value = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            value = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            value = c - 'A' + 10;
        } else {
            return 0;
        }
        uuid[digit >> 1] = static_cast<u8>((uuid[digit >> 1] << 4) | value);
        ++digit;
    }
    return digit == 32u;
}

static int certificate_dates(WebToken *token, s64 *not_before, s64 *expires) {
    void *nbf = token_json_member(&token->payload, "nbf");
    void *exp = token_json_member(&token->payload, "exp");
    if (!native_json_read_int64(nbf, not_before) || !native_json_read_int64(exp, expires)) {
        return 0;
    }
    return *not_before > 0 && *expires >= *not_before;
}

static int read_certificates(const ConnectionRequestView *request, LoginIdentity *identity) {
    NativeJsonValue certificate;
    WebToken token;
    u8 signing_key[P384_PUBLIC_BYTES];
    s64 latest_start = 0;
    s64 earliest_end = 0x7fffffffffffffffLL;
    int valid = 0;
    if (!token_json_parse(request->certificate, request->certificate_length, &certificate)) {
        return 0;
    }
    void *chain;
    chain = token_json_member(&certificate, "chain");
    if (!native_json_is_array(chain)) {
        goto cleanup;
    }
    u32 count;
    count = native_json_size(chain);
    if (!count || count > 32u) {
        goto cleanup;
    }
    u32 i;
    for (i = 0; i < count; i++) {
        const char *encoded = token_json_string(native_json_index(chain, i));
        const char *key;
        if (!token_read(&token, encoded, text_len(encoded))) {
            goto cleanup;
        }
        if (i == 0u) {
            key = token_json_string(token_json_member(&token.header, "x5u"));
            if (!p384_public_from_pem(key, text_len(key), signing_key)) {
                goto invalid_token;
            }
        }
        s64 nbf;
        s64 exp;
        if (!token_verify(&token, signing_key) || !certificate_dates(&token, &nbf, &exp)) {
            goto invalid_token;
        }
        if (nbf > latest_start) {
            latest_start = nbf;
        }
        if (exp < earliest_end) {
            earliest_end = exp;
        }
        key = token_json_string(token_json_member(&token.payload, "identityPublicKey"));
        if (!p384_public_from_pem(key, text_len(key), signing_key)) {
            goto invalid_token;
        }
        if (i + 1u < count) {
            void *authority = token_json_member(&token.payload, "certificateAuthority");
            if (!native_json_bool(authority)) {
                goto invalid_token;
            }
        } else {
            void *extra = token_json_member(&token.payload, "extraData");
            const char *name = token_json_string(token_json_member(extra, "displayName"));
            const char *uuid = token_json_string(token_json_member(extra, "identity"));
            u32 scratch = 0;
            /* Bedrock verifySelfSigned validates the chain at the leaf's nbf */
            if (nbf < latest_start || nbf > earliest_end || !name || !name[0] || text_len(name) > 128u ||
                !uuid_read(uuid, identity->uuid)) {
                goto invalid_token;
            }
            reinterpret_cast<void (*)(void *, const char *, u32 *)>(SEAM_StrCtor)(&identity->player_name, name,
                                                                                  &scratch);
            cp(identity->public_key, signing_key, sizeof(signing_key));
        }
        token_release(&token);
        continue;
    invalid_token:
        token_release(&token);
        goto cleanup;
    }
    valid = 1;
cleanup:
    token_json_release(&certificate);
    return valid;
}

static int read_client_data(const ConnectionRequestView *request, LoginIdentity *identity) {
    WebToken token;
    u8 *rgba = nullptr;
    u8 *geometry_bytes = nullptr;
    u32 rgba_length;
    u32 geometry_length = 0;
    u32 scratch = 0;
    char registered[48];
    int valid = 0;
    if (!token_read(&token, reinterpret_cast<const char *>(request->web_token), request->web_token_length)) {
        return 0;
    }
    {
        if (!token_verify(&token, identity->public_key)) {
            goto cleanup;
        }
        void *pause = token_json_member(&token.payload, "NuMC3DSHostPause");
        if (native_json_bool(pause)) {
            identity->capabilities |= PEER_CAPABILITY_HOST_PAUSE;
        }
        void *packs = token_json_member(&token.payload, "NuMC3DSNativePacks");
        if (native_json_bool(packs)) {
            identity->capabilities |= PEER_CAPABILITY_NATIVE_PACKS;
        }
        const char *skin_id = token_json_string(token_json_member(&token.payload, "SkinId"));
        const char *pixels = token_json_string(token_json_member(&token.payload, "SkinData"));
        const char *geometry_name = token_json_string(token_json_member(&token.payload, "SkinGeometryName"));
        const char *geometry = token_json_string(token_json_member(&token.payload, "SkinGeometry"));
        if (!skin_id || !skin_id[0] || !pixels) {
            goto cleanup;
        }
        rgba = static_cast<u8 *>(s->host.heap_alloc(16384u));
        if (!rgba || !token_base64_decode(pixels, text_len(pixels), rgba, 16384u, &rgba_length) ||
            (rgba_length != 8192u && rgba_length != 16384u)) {
            goto cleanup;
        }
        u32 capacity = text_len(geometry);
        if (capacity) {
            if (capacity > 256u * 1024u) {
                goto cleanup;
            }
            geometry_bytes = static_cast<u8 *>(s->host.heap_alloc(capacity));
            if (!geometry_bytes ||
                !token_base64_decode(geometry, capacity, geometry_bytes, capacity, &geometry_length)) {
                goto cleanup;
            }
        }
        if (!remote_skin_service_register(identity->uuid, skin_id, rgba, rgba_length, geometry_name, geometry_bytes,
                                          geometry_length, nullptr, 0, registered, sizeof(registered))) {
            goto cleanup;
        }
        reinterpret_cast<void (*)(void *, const char *, u32 *)>(SEAM_StrCtor)(&identity->skin_id, registered, &scratch);
        valid = 1;
    }
cleanup:
    if (rgba) {
        s->host.heap_free(rgba);
    }
    if (geometry_bytes) {
        s->host.heap_free(geometry_bytes);
    }
    token_release(&token);
    return valid;
}

int login_request_read(const void *bytes, u32 length, LoginIdentity *identity) {
    ConnectionRequestView request;
    zero(identity, sizeof(*identity));
    if (!connection_request_decode(bytes, length, &request) && read_certificates(&request, identity) &&
        read_client_data(&request, identity)) {
        return 1;
    }
    login_identity_release(identity);
    return 0;
}

void login_identity_release(LoginIdentity *identity) {
    if (identity->player_name.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&identity->player_name);
    }
    if (identity->skin_id.handle) {
        reinterpret_cast<void (*)(void *)>(SEAM_StrDtor)(&identity->skin_id);
    }
    zero(identity, sizeof(*identity));
}
