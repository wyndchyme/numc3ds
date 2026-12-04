#include "keyboard_dictionary.h"
#include "keyboard_dictionary_files.h"
#include "keyboard_dictionary_data.h"
#include "keyboard_prediction.h"
#include "world_transfer/world_transfer_fs.h"
#include "../../../../shared/keyboard/ime/ime.h"

constinit static void *dictionary{};
constinit static const void *japanese{};
static unsigned selected_language = KEYBOARD_LANGUAGE_COUNT;
constinit static unsigned installed_mask{};
constinit static int installed_scanned{};

void keyboard_dictionary_scan() {
    unsigned mask = 0;
    WtFsDirectory directory = {};
    if (wt_fs_open_directory("sdmc:/Minecraft 3DS/keyboard/languages", &directory)) {
        WtFsDirectoryEntry entries[WT_FS_DIRECTORY_BATCH];
        int count = 0;
        while (wt_fs_read_directory(&directory, entries, WT_FS_DIRECTORY_BATCH, &count) && count > 0) {
            for (int index = 0; index < count; index++) {
                char actual[WT_FS_MAX_ENTRY_NAME];
                if (wt_fs_entry_is_directory(&entries[index]) ||
                    !wt_fs_entry_name_utf8(&entries[index], actual, sizeof(actual))) {
                    continue;
                }
                for (unsigned language = 0; language < KEYBOARD_LANGUAGE_COUNT; language++) {
                    char expected[64];
                    if (keyboard_dictionary_data_name(language, expected) && streq(actual, expected) &&
                        wt_fs_entry_size(&entries[index]) == keyboard_dictionary_files[language].bytes) {
                        mask |= 1u << language;
                    }
                }
            }
        }
        wt_fs_close_directory(&directory);
    }
    installed_mask = mask;
    installed_scanned = 1;
}

int keyboard_dictionary_installed(unsigned language) {
    if (!installed_scanned) {
        keyboard_dictionary_scan();
    }
    return language < KEYBOARD_LANGUAGE_COUNT && (installed_mask & (1u << language));
}

void keyboard_dictionary_close(void *engine) {
    ime_set_alphabetic(engine, nullptr);
    ime_set_alphabetic_query(engine, nullptr);
    ime_set_alphabetic_learn(engine, nullptr);
    ime_japanese_dictionary(engine, nullptr, 0);
    japanese = nullptr;
    keyboard_prediction_close(dictionary);
    dictionary = nullptr;
    selected_language = KEYBOARD_LANGUAGE_COUNT;
}

void keyboard_dictionary_poll(void *engine) {
    if (selected_language == KEYBOARD_LANGUAGE_JAPANESE && !japanese && keyboard_prediction_ready(dictionary) == 1) {
        const void *data = keyboard_prediction_japanese(dictionary);
        if (data && ime_japanese_dictionary(engine, data, keyboard_dictionary_files[selected_language].bytes) == 0) {
            japanese = data;
        }
    }
}

int keyboard_dictionary_prepare(void *engine, unsigned language) {
    if (!engine || language >= KEYBOARD_LANGUAGE_COUNT) {
        return 0;
    }
    if (selected_language == language) {
        return 1;
    }
    keyboard_dictionary_close(engine);
    dictionary = keyboard_prediction_prepare(language);
    if (!dictionary) {
        return 0;
    }
    selected_language = language;
    if (language != KEYBOARD_LANGUAGE_JAPANESE) {
        ime_set_alphabetic(engine, dictionary);
        ime_set_alphabetic_query(engine, keyboard_prediction_query);
        ime_set_alphabetic_learn(engine, keyboard_prediction_learn);
    }
    return 1;
}
