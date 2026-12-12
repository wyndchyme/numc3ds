#include "gui_layout.h"
#include "video_settings.h"
#include "../network/auth/identity.h"

constinit static int server_override = GUI_LAYOUT_NO_OVERRIDE;
constinit static char session_key[33]{};

static const char prefix[] = "\xC2\xA7NuMC3DS:";

int gui_layout_server_override() {
    return server_override;
}

int gui_layout_effective() {
    return server_override != GUI_LAYOUT_NO_OVERRIDE ? server_override : video_settings_get(VIDEO_GUI_LAYOUT);
}

void gui_layout_server_reset() {
    server_override = GUI_LAYOUT_NO_OVERRIDE;
}

int gui_layout_new_session() {
    server_override = GUI_LAYOUT_NO_OVERRIDE;
    session_key[0] = 0;
    u8 bytes[16];
    if (!identity_random_bytes(bytes, sizeof(bytes))) {
        return 0;
    }
    static const char digits[] = "0123456789abcdef";
    for (unsigned index = 0; index < sizeof(bytes); index++) {
        session_key[index * 2] = digits[bytes[index] >> 4];
        session_key[index * 2 + 1] = digits[bytes[index] & 15];
    }
    session_key[32] = 0;
    return 1;
}

const char *gui_layout_session_key() {
    return session_key;
}

/* compares [begin, end) with a word */
static int equals(const char *begin, const char *end, const char *word) {
    while (begin < end && *word && *begin == *word) {
        begin++;
        word++;
    }
    return begin == end && !*word;
}

static void apply(const char *key, const char *key_end, const char *value, const char *value_end) {
    if (!equals(key, key_end, "gui")) {
        return;
    }
    if (equals(value, value_end, "numc3ds")) {
        server_override = VIDEO_GUI_NUMC3DS;
    } else if (equals(value, value_end, "classic")) {
        server_override = VIDEO_GUI_CLASSIC;
    } else if (equals(value, value_end, "player")) {
        server_override = GUI_LAYOUT_NO_OVERRIDE;
    }
}

int gui_layout_server_message(const char *message) {
    if (!message) {
        return 0;
    }
    for (unsigned index = 0; prefix[index]; index++) {
        if (message[index] != prefix[index]) {
            return 0;
        }
    }
    const char *cursor = message + sizeof(prefix) - 1;
    /* "<session key>:" proves the message is the server's own, not echoed text */
    if (!session_key[0]) {
        return 0;
    }
    for (unsigned index = 0; index < 32; index++) {
        if (cursor[index] != session_key[index]) {
            return 0;
        }
    }
    if (cursor[32] != ':') {
        return 0;
    }
    cursor += 33;
    while (*cursor) {
        const char *key = cursor;
        while (*cursor && *cursor != '=' && *cursor != ';') {
            cursor++;
        }
        const char *key_end = cursor;
        const char *value = cursor;
        const char *value_end = cursor;
        if (*cursor == '=') {
            value = ++cursor;
            while (*cursor && *cursor != ';') {
                cursor++;
            }
            value_end = cursor;
        }
        apply(key, key_end, value, value_end);
        if (*cursor == ';') {
            cursor++;
        }
    }
    return 1;
}
