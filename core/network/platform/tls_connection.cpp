#include <cstdlib>
#include <malloc.h>
#include <3ds/types.h>
#include <3ds.h>
#include "bearssl.h"
#include "tls_connection.h"
#include "soc_stream.h"
#include "ssl_entropy.h"
#include "../../util/secure_zero.h"
#include "../../util/string_util.h"

enum { TLS_ROOT_LIMIT = 8, TLS_DN_BYTES = 1024, TLS_KEY_BYTES = 1024 };
struct TrustedRoot {
    br_x509_trust_anchor anchor;
    u8 dn[TLS_DN_BYTES];
    u8 key[TLS_KEY_BYTES];
    size_t dn_length;
    int failed;
};

struct TlsConnection {
    char host[256];
    u16 port;
    u8 trust_digest[32];
    u64 last_used;
    br_ssl_client_context client;
    br_x509_minimal_context x509;
    br_sslio_context io;
    SocStream stream;
    HttpsResponse *response;
    u8 buffer[BR_SSL_BUFSIZE_BIDI];
    br_x509_trust_anchor anchors[TLS_ROOT_LIMIT];
    TrustedRoot roots[TLS_ROOT_LIMIT];
};

static void trust_digest(const HttpsRequest *request, u8 output[32]) {
    br_sha256_context hash;
    br_sha256_init(&hash);
    for (u32 index = 0; index < request->root_count; index++) {
        const HttpsRootCertificate *root = &request->roots[index];
        br_sha256_update(&hash, &root->length, sizeof(root->length));
        br_sha256_update(&hash, root->bytes, root->length);
    }
    br_sha256_out(&hash, output);
}

int tls_connection_reuse(TlsConnection *connection, const HttpsRequest *request, HttpsResponse *response,
                         const char *host, u16 port) {
    u8 digest[32];
    if (!connection || request->root_count > TLS_ROOT_LIMIT || connection->port != port ||
        !text_equal_within(connection->host, host, sizeof(connection->host)) ||
        svcGetSystemTick() - connection->last_used >= 30ULL * SYSCLOCK_ARM11 ||
        (br_ssl_engine_current_state(&connection->client.eng) & BR_SSL_CLOSED)) {
        return 0;
    }
    trust_digest(request, digest);
    if (!bytes_equal(digest, connection->trust_digest, sizeof(digest))) {
        return 0;
    }
    connection->response = response;
    connection->stream.error = 0;
    connection->stream.result = SOC_STREAM_OK;
    connection->stream.cancel = request->cancel;
    connection->stream.deadline = svcGetSystemTick() + (static_cast<u64>(request->timeout_ms) * SYSCLOCK_ARM11) / 1000;
    return 1;
}

void tls_connection_release(TlsConnection *connection) {
    connection->last_used = svcGetSystemTick();
    connection->response = nullptr;
    connection->stream.cancel = nullptr;
}

static void append_dn(void *context, const void *bytes, size_t length) {
    TrustedRoot *root = static_cast<TrustedRoot *>(context);
    if (length > sizeof(root->dn) - root->dn_length) {
        root->failed = 1;
        return;
    }
    cp(root->dn + root->dn_length, bytes, length);
    root->dn_length += length;
}

static int decode_root(TrustedRoot *root, const HttpsRootCertificate *certificate) {
    br_x509_decoder_context decoder;
    br_x509_decoder_init(&decoder, append_dn, root);
    br_x509_decoder_push(&decoder, certificate->bytes, certificate->length);
    br_x509_pkey *key = br_x509_decoder_get_pkey(&decoder);
    if (root->failed || !root->dn_length || !key || !br_x509_decoder_isCA(&decoder)) {
        return 0;
    }
    root->anchor.dn.data = root->dn;
    root->anchor.dn.len = root->dn_length;
    root->anchor.flags = BR_X509_TA_CA;
    root->anchor.pkey.key_type = key->key_type;
    if (key->key_type == BR_KEYTYPE_EC) {
        if (key->key.ec.qlen > sizeof(root->key)) {
            return 0;
        }
        root->anchor.pkey.key.ec = key->key.ec;
        cp(root->key, key->key.ec.q, key->key.ec.qlen);
        root->anchor.pkey.key.ec.q = root->key;
        return 1;
    }
    if (key->key_type == BR_KEYTYPE_RSA) {
        if (key->key.rsa.nlen > sizeof(root->key) || key->key.rsa.elen > sizeof(root->key) - key->key.rsa.nlen) {
            return 0;
        }
        root->anchor.pkey.key.rsa = key->key.rsa;
        cp(root->key, key->key.rsa.n, key->key.rsa.nlen);
        cp(root->key + key->key.rsa.nlen, key->key.rsa.e, key->key.rsa.elen);
        root->anchor.pkey.key.rsa.n = root->key;
        root->anchor.pkey.key.rsa.e = root->key + key->key.rsa.nlen;
        return 1;
    }
    return 0;
}

static void configure(TlsConnection *connection, const HttpsRequest *request) {
    static const u16 suites[] = {BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256};
    static const br_hash_class *const hashes[] = {&br_sha1_vtable, &br_sha224_vtable, &br_sha256_vtable,
                                                  &br_sha384_vtable, &br_sha512_vtable};
    br_ssl_engine_context *engine = &connection->client.eng;
    br_ssl_client_zero(&connection->client);
    br_ssl_engine_set_versions(engine, BR_TLS12, BR_TLS12);
    br_ssl_engine_set_suites(engine, suites, sizeof(suites) / sizeof(suites[0]));
    br_ssl_engine_set_ec(engine, &br_ec_prime_i31);
    br_ssl_engine_set_ecdsa(engine, br_ecdsa_i31_vrfy_asn1);
    br_ssl_engine_set_rsavrfy(engine, br_rsa_i31_pkcs1_vrfy);
    br_ssl_engine_set_aes_ctr(engine, &br_aes_ct_ctr_vtable);
    br_ssl_engine_set_ghash(engine, br_ghash_ctmul32);
    br_ssl_engine_set_gcm(engine, &br_sslrec_in_gcm_vtable, &br_sslrec_out_gcm_vtable);
    br_ssl_engine_set_prf_sha256(engine, br_tls12_sha256_prf);
    br_x509_minimal_init(&connection->x509, &br_sha256_vtable, connection->anchors, request->root_count);
    br_x509_minimal_set_rsa(&connection->x509, br_rsa_i31_pkcs1_vrfy);
    br_x509_minimal_set_ecdsa(&connection->x509, &br_ec_prime_i31, br_ecdsa_i31_vrfy_asn1);
    for (u32 index = 0; index < sizeof(hashes) / sizeof(hashes[0]); index++) {
        br_ssl_engine_set_hash(engine, br_sha1_ID + index, hashes[index]);
        br_x509_minimal_set_hash(&connection->x509, br_sha1_ID + index, hashes[index]);
    }
    u64 milliseconds = osGetTime();
    br_x509_minimal_set_time(&connection->x509, 693961 + milliseconds / 86400000, (milliseconds / 1000) % 86400);
    br_ssl_engine_set_x509(engine, &connection->x509.vtable);
    br_ssl_engine_set_buffer(engine, connection->buffer, sizeof(connection->buffer), 1);
}

static void failure(TlsConnection *connection) {
    connection->response->platform_error = connection->stream.error;
    connection->response->tls_error = br_ssl_engine_last_error(&connection->client.eng);
}

HttpsResult tls_connection_open(TlsConnection **output, const HttpsRequest *request, HttpsResponse *response,
                                     const char *host, u16 port) {
    *output = nullptr;
    if (!request->root_count || request->root_count > TLS_ROOT_LIMIT) {
        return HTTPS_INVALID_ARGUMENT;
    }
    TlsConnection *connection = static_cast<TlsConnection *>(memalign(8, sizeof(*connection)));
    if (!connection) {
        return HTTPS_PLATFORM_ERROR;
    }
    zero(connection, sizeof(*connection));
    connection->stream.socket = -1;
    connection->response = response;
    cp(connection->host, host, text_len(host) + 1);
    connection->port = port;
    trust_digest(request, connection->trust_digest);
    response->operation = HTTPS_OPERATION_CERTIFICATE;
    {
        for (u32 index = 0; index < request->root_count; index++) {
            if (!decode_root(&connection->roots[index], &request->roots[index])) {
                goto failed;
            }
            connection->anchors[index] = connection->roots[index].anchor;
        }
        configure(connection, request);
        u8 seed[48];
        response->operation = HTTPS_OPERATION_INITIALIZE;
        if (!ssl_entropy_fill(seed, sizeof(seed))) {
            goto failed;
        }
        br_ssl_engine_inject_entropy(&connection->client.eng, seed, sizeof(seed));
        secure_zero(seed, sizeof(seed));
        response->operation = HTTPS_OPERATION_OPEN;
        u64 deadline = svcGetSystemTick() + (static_cast<u64>(request->timeout_ms) * SYSCLOCK_ARM11) / 1000;
        if (!soc_stream_open(&connection->stream, host, port, deadline, request->cancel)) {
            goto failed;
        }
        if (!br_ssl_client_reset(&connection->client, host, 0)) {
            goto failed;
        }
        br_sslio_init(&connection->io, &connection->client.eng, soc_stream_read, &connection->stream, soc_stream_write,
                      &connection->stream);
        response->operation = HTTPS_OPERATION_HANDSHAKE;
        if (br_sslio_flush(&connection->io) < 0) {
            goto failed;
        }
        *output = connection;
        return HTTPS_OK;
    }
failed:
    failure(connection);
    HttpsResult result = tls_connection_error(connection);
    tls_connection_close(connection);
    return result;
}

HttpsResult tls_connection_error(TlsConnection *connection) {
    if (connection->stream.result == SOC_STREAM_CANCELLED) {
        return HTTPS_CANCELLED;
    }
    if (connection->stream.result == SOC_STREAM_TIMEOUT) {
        return HTTPS_TIMEOUT;
    }
    return HTTPS_PLATFORM_ERROR;
}

int tls_connection_read(TlsConnection *connection, void *bytes, u32 length) {
    int result = br_sslio_read(&connection->io, bytes, length);
    if (result < 0) {
        failure(connection);
        return br_ssl_engine_last_error(&connection->client.eng) ? -1 : 0;
    }
    return result;
}

int tls_connection_write(TlsConnection *connection, const void *bytes, u32 length) {
    if (br_sslio_write_all(&connection->io, bytes, length) || br_sslio_flush(&connection->io)) {
        failure(connection);
        return 0;
    }
    return 1;
}

void tls_connection_close(TlsConnection *connection) {
    if (!connection) {
        return;
    }
    soc_stream_close(&connection->stream);
    secure_zero(connection, sizeof(*connection));
    free(connection);
}
