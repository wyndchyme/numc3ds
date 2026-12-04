#include "pack_decrypt.h"
#include "../../network/auth/crypto.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"

enum { ENCRYPTED_HEADER_BYTES = 256, DECRYPT_STEP_BYTES = 16384 };

struct PackDecrypt {
    char source[WT_FS_MAX_PATH];
    char output[WT_FS_MAX_PATH];
    WtFsFile input_file;
    WtFsFile output_file;
    Aes256Cfb8Context cipher;
    u32 length;
    u32 offset;
    int complete;
    int failed;
    int created;
    u8 bytes[DECRYPT_STEP_BYTES];
};

PackDecrypt *pack_decrypt_begin(const char *source, const u8 *key, u32 key_length) {
    long long length;
    if (!source || !wt_fs_file_size(source, &length) || length < 0 || length > 0x7FFFFFFFLL) {
        return nullptr;
    }
    PackDecrypt *decrypt;
    decrypt = static_cast<PackDecrypt *>(s->host.heap_alloc(sizeof(*decrypt)));
    if (!decrypt) {
        return nullptr;
    }
    zero(decrypt, sizeof(*decrypt));
    if (!length && wt_fs_copy_text(decrypt->source, sizeof(decrypt->source), source)) {
        decrypt->complete = 1;
        return decrypt;
    }
    u32 read;
    if (!wt_fs_copy_text(decrypt->source, sizeof(decrypt->source), source) ||
        !wt_fs_open_file(source, 0, &decrypt->input_file) ||
        !wt_fs_read(&decrypt->input_file, 0, decrypt->bytes, length < 8 ? static_cast<u32>(length) : 8, &read) ||
        read != (length < 8 ? static_cast<u32>(length) : 8)) {
        goto failure;
    }
    u32 signature;
    signature = static_cast<u32>(decrypt->bytes[4]) | (static_cast<u32>(decrypt->bytes[5]) << 8) |
                (static_cast<u32>(decrypt->bytes[6]) << 16) | (static_cast<u32>(decrypt->bytes[7]) << 24);
    if (length < 8 || decrypt->bytes[0] != 0 || signature != 0x9BCFB9FCu) {
        wt_fs_close_file(&decrypt->input_file);
        decrypt->complete = 1;
        return decrypt;
    }
    if (!key || key_length < 32 || length <= ENCRYPTED_HEADER_BYTES ||
        aes256_cfb8_init(&decrypt->cipher, key, key) != CRYPTO_OK) {
        goto failure;
    }
    u32 path_length;
    path_length = text_len(source);
    if (path_length + sizeof(".numc3ds-decrypt") > sizeof(decrypt->output)) {
        goto failure;
    }
    cp(decrypt->output, source, path_length);
    cp(decrypt->output + path_length, ".numc3ds-decrypt", sizeof(".numc3ds-decrypt"));
    if (wt_fs_exists(decrypt->output, nullptr) ||
        !wt_fs_create_file(decrypt->output, length - ENCRYPTED_HEADER_BYTES)) {
        goto failure;
    }
    decrypt->created = 1;
    decrypt->length = static_cast<u32>(length) - ENCRYPTED_HEADER_BYTES;
    if (!wt_fs_open_file(decrypt->output, 1, &decrypt->output_file)) {
        goto failure;
    }
    return decrypt;
failure:
    pack_decrypt_close(decrypt);
    return nullptr;
}

int pack_decrypt_step(PackDecrypt *decrypt) {
    if (!decrypt || decrypt->failed) {
        return -1;
    }
    if (decrypt->complete) {
        return 1;
    }
    u32 length;
    length = decrypt->length - decrypt->offset;
    if (length > DECRYPT_STEP_BYTES) {
        length = DECRYPT_STEP_BYTES;
    }
    u32 read;
    u32 written;
    if (!wt_fs_read(&decrypt->input_file, ENCRYPTED_HEADER_BYTES + decrypt->offset, decrypt->bytes, length, &read) ||
        read != length || aes256_cfb8_decrypt(&decrypt->cipher, decrypt->bytes, decrypt->bytes, length) != CRYPTO_OK ||
        !wt_fs_write_unflushed(&decrypt->output_file, decrypt->offset, decrypt->bytes, length, &written) ||
        written != length) {
        decrypt->failed = 1;
        return -1;
    }
    decrypt->offset += length;
    if (decrypt->offset == decrypt->length) {
        if (!wt_fs_flush(&decrypt->output_file)) {
            decrypt->failed = 1;
            return -1;
        }
        wt_fs_close_file(&decrypt->input_file);
        wt_fs_close_file(&decrypt->output_file);
        decrypt->complete = 1;
        return 1;
    }
    return 0;
}

const char *pack_decrypt_path(const PackDecrypt *decrypt) {
    if (decrypt && decrypt->complete) {
        if (decrypt->created) {
            return decrypt->output;
        } else {
            return decrypt->source;
        }
    } else {
        return nullptr;
    }
}

int pack_decrypt_replace_source(PackDecrypt *decrypt) {
    if (!decrypt || !decrypt->complete || decrypt->failed) {
        return 0;
    }
    if (!decrypt->created) {
        return 1;
    }
    if (!wt_fs_delete_file(decrypt->source) || !wt_fs_rename(decrypt->output, decrypt->source)) {
        return 0;
    }
    decrypt->created = 0;
    decrypt->output[0] = 0;
    return 1;
}

void pack_decrypt_close(PackDecrypt *decrypt) {
    if (decrypt) {
        wt_fs_close_file(&decrypt->input_file);
        wt_fs_close_file(&decrypt->output_file);
        if (decrypt->created) {
            wt_fs_delete_file(decrypt->output);
        }
        zero(&decrypt->cipher, sizeof(decrypt->cipher));
        s->host.heap_free(decrypt);
    }
}
