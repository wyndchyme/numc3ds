#include "update_manifest.h"
#include "update_trust.h"
#include "../network/auth/p384.h"
#include "../util/string_util.h"
#include "../world_transfer/world_transfer_fs.h"

namespace {
char *field(char *&cursor, const char *end, char delimiter) {
    char *start = cursor;
    while (cursor < end && *cursor && *cursor != delimiter) {
        ++cursor;
    }
    if (cursor == end || *cursor != delimiter) {
        return nullptr;
    }
    *cursor++ = 0;
    return start;
}

bool number(const char *text, u32 &value) {
    value = 0;
    if (!text || !*text) {
        return false;
    }
    for (; *text; ++text) {
        if (*text < '0' || *text > '9' || value > (UINT32_MAX - (*text - '0')) / 10) {
            return false;
        }
        value = value * 10 + static_cast<u32>(*text - '0');
    }
    return true;
}

bool hash_bytes(const char *text, u8 *output) {
    if (!text || text_len(text) != 64) {
        return false;
    }
    for (u32 i = 0; i < 64; ++i) {
        const char c = text[i];
        const int nibble = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (nibble < 0) {
            return false;
        }
        if (i & 1) {
            output[i / 2] |= static_cast<u8>(nibble);
        } else {
            output[i / 2] = static_cast<u8>(nibble << 4);
        }
    }
    return true;
}

bool path_allowed(const char *path) {
    if (!path || text_len(path) >= 200 || !wt_fs_validate_relative(path)) {
        return false;
    }
    if (!streq(path, "code.ips") && !streq(path, "NUMC3DS-CHANGELOG.txt") &&
        !text_starts_with(path, "romfs/") && !text_starts_with(path, "language-files/")) {
        return false;
    }
    for (const char *at = path; *at; ++at) {
        const char c = *at;
        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
            c != '-' && c != '_' && c != '.' && c != '/') {
            return false;
        }
        if ((c == '.' || c == ' ') && (!at[1] || at[1] == '/')) {
            return false;
        }
    }
    return !streq(path, "code.ips/") && !streq(path, "romfs/") && !streq(path, "language-files/");
}

bool tag_allowed(const char *tag) {
    if (!tag || !*tag || text_len(tag) > 64 || tag[0] == '.') {
        return false;
    }
    for (; *tag; ++tag) {
        const char c = *tag;
        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
            c != '-' && c != '_' && c != '.') {
            return false;
        }
    }
    return true;
}
}

bool update_manifest_parse(UpdateManifest &manifest, u8 *bytes, u32 length) {
    if (length <= P384_SIGNATURE_BYTES || length > UpdateManifestLimit) {
        return false;
    }
    const u32 content_length = length - P384_SIGNATURE_BYTES;
    u8 digest[P384_DIGEST_BYTES];
    if (!p384_sha384(bytes, content_length, digest) ||
        !p384_verify_sha384(update_public_key, digest, bytes + content_length)) {
        return false;
    }
    char *cursor = reinterpret_cast<char *>(bytes);
    const char *end = cursor + content_length;
    const char *format = field(cursor, end, '\n');
    const char *title = field(cursor, end, '\n');
    const char *revision = field(cursor, end, '\n');
    u32 notes_size;
    if (!format || !streq(format, "NUMC3DS_UPDATE_1") || !title || !streq(title, "00040000001B8700") ||
        !revision || !streq(revision, "9408") || !number(field(cursor, end, '\n'), manifest.base_build) ||
        !number(field(cursor, end, '\n'), manifest.build) || !manifest.build ||
        !number(field(cursor, end, '\n'), manifest.count) || !manifest.count || manifest.count > UpdateEntryLimit ||
        !number(field(cursor, end, '\n'), notes_size) || !notes_size || notes_size > UpdateNotesLimit ||
        notes_size > static_cast<u32>(end - cursor)) {
        return false;
    }
    cp(manifest.notes, cursor, notes_size);
    manifest.notes[notes_size] = 0;
    if (text_len(manifest.notes) != notes_size) {
        return false;
    }
    for (const char *at = manifest.notes; *at;) {
        u32 scalar;
        if (!wt_fs_utf8_next(&at, &scalar) || (scalar < 32 && scalar != '\n') || scalar == 0xa7) {
            return false;
        }
    }
    cursor += notes_size;
    for (u32 i = 0; i < manifest.count; ++i) {
        auto &entry = manifest.entries[i];
        const char *action = field(cursor, end, '\t');
        entry.remove = action && streq(action, "-");
        if (!action || (!entry.remove && !streq(action, "+")) ||
            !number(field(cursor, end, '\t'), entry.size) || entry.size > 128u * 1024 * 1024) {
            return false;
        }
        entry.hash_text = field(cursor, end, '\t');
        entry.tag = field(cursor, end, '\t');
        entry.path = field(cursor, end, '\n');
        if (!hash_bytes(entry.hash_text, entry.hash) || !entry.tag ||
            (entry.remove ? *entry.tag != 0 : !tag_allowed(entry.tag)) || !path_allowed(entry.path) ||
            ((entry.remove || !entry.size) &&
             (str_case_eq(entry.path, UpdateCodePatchPath) || str_case_eq(entry.path, UpdateNativeModulePath)))) {
            return false;
        }
        for (u32 earlier = 0; earlier < i; ++earlier) {
            if (str_case_eq(manifest.entries[earlier].path, entry.path)) {
                return false;
            }
        }
    }
    return cursor == end;
}
