#include <3ds/types.h>
#include "../seams.h"

enum {
    START_SCREEN_SPLASHES_BEGIN = 0x120,
    START_SCREEN_SPLASHES_END = 0x124,
    START_SCREEN_SPLASH_INDEX = 0x12C,
};

/* system settings blocks; the same IDs libctru passes to CFGU_GetConfigInfoBlk2 */
enum {
    CFG_BLOCK_USER_NAME = 0x000A0000,
    CFG_BLOCK_BIRTHDAY = 0x000A0001,
};

/* nn::cfg::CTR::Birthday; month and day are zero when the block cannot be read */
struct ConsoleBirthday {
    s8 month;
    s8 day;
};

using StringCtorFn = void *(*)(void *, const char *, void *);
using VectorPushBackFn = void (*)(void *, void *);
using StringDtorFn = void (*)(void *);
using RandomNextIntFn = int (*)(int);
using ResourceLocationCtorFn = void (*)(void *, const char *, u32);
using ResourceReadDispatchFn = void (*)(void *, u32 *);
using ReaderCtorFn = void (*)(void *);
using ReaderAttachFn = int (*)(void *, u32);
using ReaderSizeFn = u32 (*)(void *);
using ReaderReadFn = int (*)(void *, void *, u32);
using ReaderCleanupFn = void (*)(void *);

static u32 umod(u32 num, u32 den) {
    return static_cast<u32>((reinterpret_cast<unsigned long long (*)(u32, u32)>(SEAM_aeabi_uidivmod))(num, den) >> 32);
}

static void *heap_alloc(u32 size) {
    return (reinterpret_cast<void *(*)(u32, void *)>(SEAM_Heap_allocWithSelector))(
        size, reinterpret_cast<void *>(SEAM_game_alloc_selector));
}

static void heap_free(void *ptr) {
    if (ptr) {
        (reinterpret_cast<void (*)(void *, int)>(SEAM_Heap_free))(ptr, -1);
    }
}

static void mem_zero(void *dst, u32 size) {
    volatile u8 *d = static_cast<volatile u8 *>(dst);
    while (size--) {
        *d++ = 0;
    }
}

static int match_key(const char *p, const char *k) {
    for (int i = 0; k[i]; i++) {
        if (p[i] != k[i]) {
            return 0;
        }
    }
    return 1;
}

static int try_read_path(const char *path, u32 loader_id, u8 **bytes_out, u32 *length_out) {
    u32 location[5];
    u32 reader[6];
    u32 resource_handle = SEAM_default_resource_handle;

    mem_zero(location, sizeof(location));
    mem_zero(reader, sizeof(reader));

    (reinterpret_cast<ResourceLocationCtorFn>(SEAM_ResourceLocation_ctor))(location, path, loader_id);
    (reinterpret_cast<ReaderCtorFn>(SEAM_ResourceFile_constructor))(reader);
    (reinterpret_cast<ResourceReadDispatchFn>(SEAM_ResourceRead_dispatch))(location, &resource_handle);

    if ((reinterpret_cast<ReaderAttachFn>(SEAM_ResourceFile_open))(reader, resource_handle)) {
        u32 size = (reinterpret_cast<ReaderSizeFn>(SEAM_ResourceFile_getSize))(reader);
        if (size > 0 && size <= 131072) {
            u8 *bytes = static_cast<u8 *>(heap_alloc(size + 1));
            if (bytes) {
                if ((reinterpret_cast<ReaderReadFn>(SEAM_ResourceFile_read))(reader, bytes, size)) {
                    bytes[size] = 0;
                    (reinterpret_cast<ReaderCleanupFn>(SEAM_ResourceFile_close))(reader);
                    (reinterpret_cast<ReaderCleanupFn>(SEAM_ResourceFile_destructor))(reader);
                    *bytes_out = bytes;
                    *length_out = size;
                    return 1;
                }
                heap_free(bytes);
            }
        }
        (reinterpret_cast<ReaderCleanupFn>(SEAM_ResourceFile_close))(reader);
        (reinterpret_cast<ReaderCleanupFn>(SEAM_ResourceFile_destructor))(reader);
    } else {
        (reinterpret_cast<ReaderCleanupFn>(SEAM_ResourceFile_destructor))(reader);
    }
    return 0;
}

static int load_splashes_file(u8 **bytes_out, u32 *length_out) {
    if (!bytes_out || !length_out) {
        return 0;
    }
    *bytes_out = nullptr;
    *length_out = 0;

    return try_read_path("resourcepacks/vanilla/splashes.json", 6, bytes_out, length_out);
}

static int read_config_block(u32 block_id, void *out, u32 size) {
    using GetConfigInfoBlockFn = s32 (*)(void *, u32, u32);
    return (reinterpret_cast<GetConfigInfoBlockFn>(SEAM_cfguGetConfigInfoBlk2))(out, size, block_id) >= 0;
}

static void read_console_profile(char *out_name, u32 max_len, ConsoleBirthday *birthday) {
    using CfguInitFn = s32 (*)();
    using CfguExitFn = s32 (*)();
    u16 raw_name[14];
    u32 out_len = 0;
    int got_name = 0;

    mem_zero(raw_name, sizeof(raw_name));
    mem_zero(birthday, sizeof(*birthday));

    if ((reinterpret_cast<CfguInitFn>(SEAM_cfguInit))() >= 0) {
        got_name = read_config_block(CFG_BLOCK_USER_NAME, raw_name, sizeof(raw_name));
        if (!read_config_block(CFG_BLOCK_BIRTHDAY, birthday, sizeof(*birthday))) {
            mem_zero(birthday, sizeof(*birthday));
        }
        (reinterpret_cast<CfguExitFn>(SEAM_cfguExit))();
    }

    if (got_name) {
        for (int i = 0; i < 10; i++) {
            u16 c = raw_name[i];
            if (c == 0) {
                break;
            }
            if (c < 0x80) {
                if (out_len + 1 < max_len) {
                    out_name[out_len++] = static_cast<char>(c);
                }
            } else if (c < 0x800) {
                if (out_len + 2 < max_len) {
                    out_name[out_len++] = static_cast<char>(0xC0 | (c >> 6));
                    out_name[out_len++] = static_cast<char>(0x80 | (c & 0x3F));
                }
            } else {
                if (out_len + 3 < max_len) {
                    out_name[out_len++] = static_cast<char>(0xE0 | (c >> 12));
                    out_name[out_len++] = static_cast<char>(0x80 | ((c >> 6) & 0x3F));
                    out_name[out_len++] = static_cast<char>(0x80 | (c & 0x3F));
                }
            }
        }
    }

    if (out_len == 0) {
        const char *fallback = "Steve";
        int i = 0;
        while (fallback[i] && static_cast<u32>(i) + 1 < max_len) {
            out_name[i] = fallback[i];
            i++;
        }
        out_name[i] = 0;
    } else {
        out_name[out_len] = 0;
    }
}

static const u16 days_before_month[13] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};

static void get_system_datetime(int *out_month, int *out_day, int *out_hour) {
    using DateTimeGetNowFn = void (*)(u64 *out_milliseconds);
    const u64 day_milliseconds = 86400000ULL;
    const u64 hour_milliseconds = 3600000ULL;
    u64 remaining_milliseconds = 0;
    u32 days = 0;
    u32 y = 2000;

    (reinterpret_cast<DateTimeGetNowFn>(SEAM_nn_fnd_DateTime_GetNow))(&remaining_milliseconds);

    for (;;) {
        u32 diy = ((umod(y, 4u) == 0 && umod(y, 100u) != 0) || (umod(y, 400u) == 0)) ? 366 : 365;
        u64 year_milliseconds = diy == 366 ? 31622400000ULL : 31536000000ULL;
        if (remaining_milliseconds < year_milliseconds) {
            break;
        }
        remaining_milliseconds -= year_milliseconds;
        y++;
    }

    while (remaining_milliseconds >= day_milliseconds) {
        remaining_milliseconds -= day_milliseconds;
        days++;
    }

    if (out_hour) {
        int hour = 0;
        while (remaining_milliseconds >= hour_milliseconds) {
            remaining_milliseconds -= hour_milliseconds;
            hour++;
        }
        *out_hour = hour;
    }

    int leap = ((umod(y, 4u) == 0 && umod(y, 100u) != 0) || (umod(y, 400u) == 0)) ? 1 : 0;
    for (int m = 12; m >= 1; m--) {
        u32 threshold = days_before_month[m - 1] + (m > 2 ? leap : 0);
        if (days >= threshold) {
            if (out_month) {
                *out_month = m;
            }
            if (out_day) {
                *out_day = static_cast<int>(days - threshold + 1);
            }
            return;
        }
    }
    if (out_month) {
        *out_month = 1;
    }
    if (out_day) {
        *out_day = 1;
    }
}

static char to_lower_char(char c) {
    if (c >= 'A' && c <= 'Z') {
        return static_cast<char>(c + 32);
    }
    return c;
}

static int match_ci(const char *p, const char *k) {
    for (int i = 0; k[i]; i++) {
        if (!p[i] || to_lower_char(p[i]) != to_lower_char(k[i])) {
            return 0;
        }
    }
    return 1;
}

static int match_word(const char *p, const char *k) {
    int i;
    for (i = 0; k[i]; i++) {
        if (!p[i] || to_lower_char(p[i]) != to_lower_char(k[i])) {
            return 0;
        }
    }
    char next = p[i];
    if (next == 0 || next == ' ' || next == ',' || next == ']') {
        return 1;
    }
    return 0;
}

static int parse_two_digits(const char *p) {
    if (p[0] >= '0' && p[0] <= '9' && p[1] >= '0' && p[1] <= '9') {
        return (p[0] - '0') * 10 + (p[1] - '0');
    }
    return -1;
}

static int parse_int_simple(const char **p) {
    int val = 0;
    while (**p >= '0' && **p <= '9') {
        val = val * 10 + (**p - '0');
        (*p)++;
    }
    return val;
}

static int parse_splash_metadata(const char *src, int cur_month, int cur_day, int cur_hour,
                                 const ConsoleBirthday *birthday, int *out_weight, int *out_force,
                                 const char **out_text) {
    const char *p = src;
    *out_weight = 1;
    *out_force = 0;
    *out_text = src;

    if (*p != '[') {
        return 1;
    }

    while (*p == '[') {
        if (match_ci(p, "[playername]") || match_ci(p, "[player_name]") || match_ci(p, "[player]")) {
            break;
        }

        const char *tag_start = p + 1;
        const char *tag_end = tag_start;
        while (*tag_end && *tag_end != ']') {
            tag_end++;
        }
        if (!*tag_end) {
            break;
        }

        const char *t = tag_start;
        while (t < tag_end) {
            while (t < tag_end && (*t == ' ' || *t == ',')) {
                t++;
            }
            if (t >= tag_end) {
                break;
            }

            if (match_ci(t, "date:")) {
                t += 5;
                int m1 = parse_two_digits(t);
                t += 2;
                if (*t == '-') {
                    t++;
                }
                int d1 = parse_two_digits(t);
                t += 2;
                int m2 = m1;
                int d2 = d1;
                if (t + 1 < tag_end && t[0] == '.' && t[1] == '.') {
                    t += 2;
                    m2 = parse_two_digits(t);
                    t += 2;
                    if (*t == '-') {
                        t++;
                    }
                    d2 = parse_two_digits(t);
                    t += 2;
                }
                int cur_code = cur_month * 100 + cur_day;
                int start_code = m1 * 100 + d1;
                int end_code = m2 * 100 + d2;
                if (start_code <= end_code) {
                    if (cur_code < start_code || cur_code > end_code) {
                        return 0;
                    }
                } else {
                    if (cur_code < start_code && cur_code > end_code) {
                        return 0;
                    }
                }
            } else if (match_word(t, "birthday")) {
                if (cur_month != birthday->month || cur_day != birthday->day) {
                    return 0;
                }
                t += 8;
            } else if (match_word(t, "force")) {
                *out_force = 1;
                t += 5;
            } else if (match_ci(t, "weight:")) {
                t += 7;
                *out_weight = parse_int_simple(&t);
            } else if (match_ci(t, "priority:")) {
                t += 9;
                *out_weight = parse_int_simple(&t);
            } else if (match_word(t, "morning")) {
                if (cur_hour < 5 || cur_hour >= 12) {
                    return 0;
                }
                t += 7;
            } else if (match_word(t, "afternoon")) {
                if (cur_hour < 12 || cur_hour >= 17) {
                    return 0;
                }
                t += 9;
            } else if (match_word(t, "evening")) {
                if (cur_hour < 17 || cur_hour >= 22) {
                    return 0;
                }
                t += 7;
            } else if (match_word(t, "night")) {
                if (cur_hour >= 5 && cur_hour < 22) {
                    return 0;
                }
                t += 5;
            } else if (match_ci(t, "hour:")) {
                t += 5;
                int h1 = parse_int_simple(&t);
                int h2 = h1;
                if (*t == '-') {
                    t++;
                    h2 = parse_int_simple(&t);
                }
                if (h1 <= h2) {
                    if (cur_hour < h1 || cur_hour > h2) {
                        return 0;
                    }
                } else {
                    if (cur_hour < h1 && cur_hour > h2) {
                        return 0;
                    }
                }
            } else {
                while (t < tag_end && *t != ',') {
                    t++;
                }
            }
        }

        p = tag_end + 1;
        while (*p == ' ') {
            p++;
        }
    }

    *out_text = p;
    return 1;
}

static void replace_player_name(char *dst, u32 dst_size, const char *src, const char *username) {
    u32 si = 0;
    u32 di = 0;
    u32 ulen = 0;
    while (username[ulen]) {
        ulen++;
    }

    while (src[si] && di + 1 < dst_size) {
        if (match_ci(src + si, "[playername]")) {
            u32 ui = 0;
            while (ui < ulen && di + 1 < dst_size) {
                dst[di++] = username[ui++];
            }
            si += 12;
        } else if (match_ci(src + si, "[player_name]")) {
            u32 ui = 0;
            while (ui < ulen && di + 1 < dst_size) {
                dst[di++] = username[ui++];
            }
            si += 13;
        } else if (match_ci(src + si, "[player]")) {
            u32 ui = 0;
            while (ui < ulen && di + 1 < dst_size) {
                dst[di++] = username[ui++];
            }
            si += 8;
        } else {
            dst[di++] = src[si++];
        }
    }
    dst[di] = 0;
}

extern "C" [[gnu::section(".entry"), gnu::used]] void numc3ds_build_splashes(void *screen) {
    u8 *json_bytes = nullptr;
    u32 json_len = 0;
    char buffer[256];
    char username[48];
    u32 splash_count = 0;
    int cur_month = 0;
    int cur_day = 0;
    int cur_hour = 0;
    ConsoleBirthday birthday;
    u32 force_indices[16];
    u32 force_count = 0;

    if (!screen) {
        return;
    }
    void *vec = static_cast<u8 *>(screen) + START_SCREEN_SPLASHES_BEGIN;
    read_console_profile(username, sizeof(username), &birthday);
    get_system_datetime(&cur_month, &cur_day, &cur_hour);

    if (load_splashes_file(&json_bytes, &json_len) && json_bytes && json_len > 0) {
        const char *p = reinterpret_cast<const char *>(json_bytes);
        const char *end = p + json_len;

        while (p + 10 < end) {
            if (match_key(p, "\"splashes\"")) {
                p += 10;
                break;
            }
            p++;
        }

        while (p < end && *p != '[') {
            p++;
        }
        if (p < end) {
            p++;
        }

        while (p < end) {
            while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ',')) {
                p++;
            }
            if (p >= end || *p == ']') {
                break;
            }
            if (*p == '"') {
                p++;
                u32 bi = 0;
                while (p < end && *p != '"') {
                    if (*p == '\\' && (p + 1) < end) {
                        p++;
                        if (*p == 'n') {
                            buffer[bi++] = '\n';
                        } else if (*p == 'r') {
                            buffer[bi++] = '\r';
                        } else if (*p == 't') {
                            buffer[bi++] = '\t';
                        } else if (*p == 'u' && (p + 4) < end) {
                            u32 val = 0;
                            for (int hi = 1; hi <= 4; hi++) {
                                char c = p[hi];
                                val <<= 4;
                                if (c >= '0' && c <= '9') {
                                    val |= static_cast<u32>((c - '0'));
                                } else if (c >= 'a' && c <= 'f') {
                                    val |= static_cast<u32>((c - 'a' + 10));
                                } else if (c >= 'A' && c <= 'F') {
                                    val |= static_cast<u32>((c - 'A' + 10));
                                }
                            }
                            p += 4;
                            if (val < 0x80) {
                                buffer[bi++] = static_cast<char>(val);
                            } else if (val < 0x800) {
                                if (bi + 2 < sizeof(buffer)) {
                                    buffer[bi++] = static_cast<char>((0xC0 | (val >> 6)));
                                    buffer[bi++] = static_cast<char>((0x80 | (val & 0x3F)));
                                }
                            } else {
                                if (bi + 3 < sizeof(buffer)) {
                                    buffer[bi++] = static_cast<char>((0xE0 | (val >> 12)));
                                    buffer[bi++] = static_cast<char>((0x80 | ((val >> 6) & 0x3F)));
                                    buffer[bi++] = static_cast<char>((0x80 | (val & 0x3F)));
                                }
                            }
                        } else {
                            buffer[bi++] = *p;
                        }
                    } else {
                        buffer[bi++] = *p;
                    }
                    if (bi + 1 >= sizeof(buffer)) {
                        break;
                    }
                    p++;
                }
                buffer[bi] = 0;
                if (p < end && *p == '"') {
                    p++;
                }

                if (bi > 0) {
                    int weight = 1;
                    int force = 0;
                    const char *clean_text = buffer;

                    if (parse_splash_metadata(buffer, cur_month, cur_day, cur_hour, &birthday, &weight, &force,
                                              &clean_text)) {
                        char final_buf[256];
                        replace_player_name(final_buf, sizeof(final_buf), clean_text, username);

                        if (weight < 1) {
                            weight = 1;
                        }
                        if (weight > 50) {
                            weight = 50;
                        }

                        u32 first_idx = splash_count;
                        for (int w = 0; w < weight; w++) {
                            char dummy_alloc[4];
                            char str_obj[16];
                            mem_zero(str_obj, sizeof(str_obj));
                            (reinterpret_cast<StringCtorFn>(SEAM_StrCtor))(str_obj, final_buf, dummy_alloc);
                            (reinterpret_cast<VectorPushBackFn>(SEAM_VectorString_pushBack))(vec, str_obj);
                            (reinterpret_cast<StringDtorFn>(SEAM_StrDtor))(str_obj);
                            splash_count++;
                        }

                        if (force && force_count < 16) {
                            force_indices[force_count++] = first_idx;
                        }
                    }
                }
            } else {
                p++;
            }
        }

        heap_free(json_bytes);
    }

    if (splash_count == 0) {
        char dummy_alloc[4];
        char str_obj[16];
        mem_zero(str_obj, sizeof(str_obj));
        (reinterpret_cast<StringCtorFn>(SEAM_StrCtor))(str_obj, "You aren't supposed to see this! Contact devs!",
                                                       dummy_alloc);
        (reinterpret_cast<VectorPushBackFn>(SEAM_VectorString_pushBack))(vec, str_obj);
        (reinterpret_cast<StringDtorFn>(SEAM_StrDtor))(str_obj);
        splash_count = 1;
    }

    {
        u32 start = *reinterpret_cast<u32 *>((static_cast<u8 *>(screen) + START_SCREEN_SPLASHES_BEGIN));
        u32 finish = *reinterpret_cast<u32 *>((static_cast<u8 *>(screen) + START_SCREEN_SPLASHES_END));
        u32 count = (finish >= start) ? ((finish - start) >> 2) : splash_count;

        if (force_count > 0) {
            u32 pick = 0;
            if (force_count > 1) {
                pick = static_cast<u32>(
                    (reinterpret_cast<RandomNextIntFn>(SEAM_Random_genInt))(static_cast<int>(force_count)));
                if (pick >= force_count) {
                    pick = 0;
                }
            }
            *reinterpret_cast<u32 *>((static_cast<u8 *>(screen) + START_SCREEN_SPLASH_INDEX)) = force_indices[pick];
        } else if (count > 0) {
            *reinterpret_cast<u32 *>((static_cast<u8 *>(screen) + START_SCREEN_SPLASH_INDEX)) =
                static_cast<u32>((reinterpret_cast<RandomNextIntFn>(SEAM_Random_genInt))(static_cast<int>(count)));
        }
    }
}
