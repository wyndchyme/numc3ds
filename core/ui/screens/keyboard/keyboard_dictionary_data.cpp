#include "keyboard_dictionary_data.h"
#include "keyboard_dictionary_files.h"
#include "resourcepack/conversion/pack_input_file.h"
#include <cstdlib>

enum { DICTIONARY_READ_BYTES = 64 * 1024 };

int keyboard_dictionary_data_name(unsigned language, char name[64]) {
    if (language >= KEYBOARD_LANGUAGE_COUNT) {
        return 0;
    }
    copy_text(name, keyboard_dictionary_files[language].name, 63);
    return append_text_checked(name, 64, language == KEYBOARD_LANGUAGE_JAPANESE ? ".wnn" : ".dict");
}

void *keyboard_dictionary_data_load(unsigned language, u32 request, const std::atomic<u32> *requested,
                                    unsigned *bytes) {
    char name[64], path[128];
    *bytes = 0;
    if (!keyboard_dictionary_data_name(language, name) ||
        std::atomic_load_explicit(requested, std::memory_order_acquire) != request) {
        return nullptr;
    }
    copy_text(path, "sdmc:/Minecraft 3DS/keyboard/languages/", sizeof(path) - 1);
    if (!append_text_checked(path, sizeof(path), name)) {
        return nullptr;
    }
    PackInputFile file = {};
    if (!pack_input_file_open(path, &file)) {
        return nullptr;
    }
    u32 size = 0;
    u8 *data = nullptr;
    if (pack_input_file_size(&file, &size) && size == keyboard_dictionary_files[language].bytes) {
        data = static_cast<u8 *>(malloc(size));
    }
    if (!data) {
        pack_input_file_close(&file);
        return nullptr;
    }
    Sha256Context hash;
    sha256_init(&hash);
    u32 position = 0;
    while (position < size && std::atomic_load_explicit(requested, std::memory_order_acquire) == request) {
        u32 count = size - position;
        if (count > DICTIONARY_READ_BYTES) {
            count = DICTIONARY_READ_BYTES;
        }
        u32 read = 0;
        if (!pack_input_file_read(&file, position, data + position, count, &read) || read != count) {
            break;
        }
        sha256_update(&hash, data + position, read);
        position += read;
    }
    pack_input_file_close(&file);
    u8 digest[CRYPTO_SHA256_BYTES];
    sha256_final(&hash, digest);
    if (position != size || std::atomic_load_explicit(requested, std::memory_order_acquire) != request ||
        !bytes_equal(digest, keyboard_dictionary_files[language].digest, sizeof(digest))) {
        free(data);
        return nullptr;
    }
    *bytes = size;
    return data;
}
