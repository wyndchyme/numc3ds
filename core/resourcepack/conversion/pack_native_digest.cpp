#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_native_digest.h"
#include "pack_content_hash.h"
#include "../../network/auth/crypto.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"

struct InputHash {
    Sha256Context strong;
    PackContentHash quick;
    PackContentHash sources;
    int use_strong;
    int use_quick;
    int use_sources;
    u32 prefix_length;
    PackFileDigests *files;
    u32 file_index;
    u32 cpu_ms, bytes;
    bool measure;
};

static void input_hash_update(InputHash *hash, const void *bytes, u32 count) {
    if (hash->use_quick) {
        pack_content_hash_update(&hash->quick, bytes, count);
    }
    if (hash->use_strong) {
        sha256_update(&hash->strong, bytes, count);
    }
}
static void input_hash_final(InputHash *hash, u8 *digest, u8 *quick) {
    if (digest) {
        sha256_final(&hash->strong, digest);
    }
    if (quick) {
        pack_content_hash_final(&hash->quick, quick);
    }
}

static void digest_input_header(InputHash *hash, const NativeInput *input, u32 prefix_length) {
    const char *relative = input->path + prefix_length;
    input_hash_update(hash, relative, text_len(relative) + 1);
    input_hash_update(hash, &input->bytes, sizeof(input->bytes));
}

static int hash_begin(void *context, const NativeInput *input) {
    InputHash *hash = static_cast<InputHash *>(context);
    digest_input_header(hash, input, hash->prefix_length);
    if (hash->use_sources && input->texture != 2) {
        const char *relative = input->path + hash->prefix_length;
        pack_content_hash_update(&hash->sources, relative, text_len(relative) + 1);
        pack_content_hash_update(&hash->sources, &input->bytes, sizeof(input->bytes));
    }
    return 1;
}
static int hash_data(void *context, const NativeInput *input, const void *bytes, u32 count) {
    InputHash *hash = static_cast<InputHash *>(context);
    u32 started = hash->measure ? reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() : 0;
    input_hash_update(hash, bytes, count);
    if (hash->use_sources && input->texture != 2) {
        pack_content_hash_update(&hash->sources, bytes, count);
    }
    if (hash->measure) {
        hash->cpu_ms += reinterpret_cast<u32 (*)()>(SEAM_RakNet_GetTimeMS)() - started;
        hash->bytes += count;
    }
    return 1;
}
static int hash_checksums(void *context, const NativeInput *, const u8 digest[32], u32) {
    InputHash *hash = static_cast<InputHash *>(context);
    pack_file_digests_set(hash->files, hash->file_index++, digest);
    return 1;
}
int pack_native_input_fingerprint_files(const NativeInput *inputs, u32 prefix_length, u32 revision, u8 digest[32],
                                        u8 quick[16], u8 sources[16], PackFileDigests *files) {
    InputHash hash;
    hash.measure = net_log_enabled(NET_LOG_INFO);
    hash.cpu_ms = hash.bytes = 0;
    hash.files = files;
    hash.file_index = 0;
    hash.use_strong = digest != nullptr;
    hash.prefix_length = prefix_length;
    hash.use_quick = quick != nullptr;
    hash.use_sources = sources != nullptr;
    if (digest) {
        sha256_init(&hash.strong);
    }
    pack_content_hash_init(&hash.quick);
    input_hash_update(&hash, &revision, sizeof(revision));
    if (sources) {
        const u32 source_revision = 2;
        pack_content_hash_init(&hash.sources);
        pack_content_hash_update(&hash.sources, &source_revision, sizeof(source_revision));
    }
    const PackInputVisitor visitor = {.begin = hash_begin,
                                      .data = hash_data,
                                      .end = nullptr,
                                      .checksum_flags = files ? static_cast<u32>(PACK_INPUT_SHA256) : 0u,
                                      .checksums = files ? hash_checksums : nullptr,
                                      .resolve = {}};
    int success = pack_input_read(inputs, &visitor, &hash);
    if (success) {
        input_hash_final(&hash, digest, quick);
    }
    if (success && sources) {
        pack_content_hash_final(&hash.sources, sources);
    }
    DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_native_digest_native_hash_timing(hash.bytes, hash.cpu_ms));
    return success;
}

int pack_native_input_fingerprint(const NativeInput *inputs, u32 prefix_length, u32 revision, u8 digest[32],
                                  u8 quick[16], u8 sources[16]) {
    return pack_native_input_fingerprint_files(inputs, prefix_length, revision, digest, quick, sources, nullptr);
}

int pack_native_input_digest(const NativeInput *inputs, u32 prefix_length, u32 revision, u8 digest[32]) {
    return pack_native_input_fingerprint(inputs, prefix_length, revision, digest, nullptr, nullptr);
}
