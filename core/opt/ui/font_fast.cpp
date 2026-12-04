#include "ui/framework/ui_resource_views.h"
#include "../../seams.h"
#include "font_fast.h"
#include "../../state.h"

struct FontAsciiCache {
    void *font;
    float base_scale;
    u8 widths[128];
    u8 space_width;
    u8 initialized;
};

constinit static FontAsciiCache s_font_cache{};
constinit static NuMC3DS_Hook s_font_hook{};
constinit static NuMC3DS_Hook s_utf8_hook{};

using Utf8DecodeFn = int (*)(const char *, int, u32 *);

static int is_format_code(char next) {
    char c = next;
    if (c >= 'A' && c <= 'Z') {
        c = static_cast<char>(c + ('a' - 'A'));
    }
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'k' && c <= 'o') || c == 'r' || c == 'g' ||
           c == 'h' || c == 'i' || c == 'j' || c == 'p' || c == 'q' || c == 's' || c == 't' || c == 'u';
}

static int numc3ds_utf8_decode_char(const char *src, int length, u32 *out_codepoint) {
    if (src && out_codepoint && length >= 2 && static_cast<u8>(src[0]) == 0xA7u && is_format_code(src[1])) {
        *out_codepoint = 0x1Eu;
        return 1;
    }
    int consumed = reinterpret_cast<Utf8DecodeFn>(s_utf8_hook.trampoline)(src, length, out_codepoint);
    if (consumed > 0 && out_codepoint && *out_codepoint == 0x00A7u) {
        if (consumed < length && is_format_code(src[consumed])) {
            *out_codepoint = 0x1Eu;
        }
    }
    return consumed;
}

static int font_lookup_glyph_width(void *font, u32 codepoint) {
    if (!font) {
        return 0;
    }
    void **tree_root_ptr = &static_cast<UiFontView *>(font)->glyph_tree;
    void *header = *tree_root_ptr;
    if (!header) {
        return 0;
    }

    void *node = *(static_cast<void **>(header) + 1);
    void *found = header;

    while (node) {
        u32 key = *(static_cast<u32 *>(node) + 4);
        if (key >= codepoint) {
            found = node;
            node = *(static_cast<void **>(node) + 2);
        } else {
            node = *(static_cast<void **>(node) + 3);
        }
    }

    if (found != header && *(static_cast<u32 *>(found) + 4) == codepoint) {
        int raw_w = *(static_cast<int *>(found) + 11);
        float base_scale = static_cast<UiFontView *>(font)->scale;
        return static_cast<int>(static_cast<float>(raw_w) * base_scale);
    }
    return 0;
}

static void font_cache_update(void *font, float base_scale) {
    s_font_cache.font = font;
    s_font_cache.base_scale = base_scale;
    s_font_cache.space_width = static_cast<u8>(static_cast<int>(base_scale * 4.0f));

    for (u32 c = 0; c < 128; c++) {
        s_font_cache.widths[c] = static_cast<u8>(font_lookup_glyph_width(font, c));
    }
    s_font_cache.widths[' '] = s_font_cache.space_width;
    s_font_cache.widths[0] = s_font_cache.space_width;
    s_font_cache.initialized = 1;
}

[[gnu::pcs("aapcs-vfp")]] int font_fast_getTextWidth(void *font, const void *str_obj, int flag, float scale) {
    if (!font || !str_obj) {
        return 0;
    }
    const char *src = *static_cast<const char *const *>(str_obj);
    if (!src) {
        return 0;
    }
    int remaining = *reinterpret_cast<const int *>(src - 4);
    if (remaining <= 0) {
        return 0;
    }

    float base_scale = static_cast<UiFontView *>(font)->scale;
    if (!s_font_cache.initialized || s_font_cache.font != font || s_font_cache.base_scale != base_scale) {
        font_cache_update(font, base_scale);
    }

    int current_line_width = 0;
    int max_line_width = 0;
    int bold = 0;

    while (remaining > 0) {
        u8 b = static_cast<u8>(*src);
        u32 codepoint;
        int consumed;

        if (b < 0x80) {
            codepoint = b;
            consumed = 1;
        } else {
            consumed =
                reinterpret_cast<int (*)(const char *, int, u32 *)>(SEAM_utf8_decode_char)(src, remaining, &codepoint);
            if (consumed <= 0) {
                break;
            }
        }

        src += consumed;
        remaining -= consumed;

        if (flag == 0 && (codepoint == 0x1Eu || codepoint == 0x00A7u)) {
            if (remaining >= 1) {
                char fmt = *src;
                if (fmt == 'l' || fmt == 'L') {
                    bold = 1;
                } else if (fmt == 'r' || fmt == 'R') {
                    bold = 0;
                }
                src++;
                remaining--;
            }
            continue;
        }

        int w;
        if (codepoint == 0x20 || codepoint == 0xA0 || codepoint == 0) {
            w = s_font_cache.space_width;
        } else if (codepoint < 128) {
            w = s_font_cache.widths[codepoint];
        } else {
            w = font_lookup_glyph_width(font, codepoint);
        }

        if (codepoint == 0x0A) {
            if (current_line_width > max_line_width) {
                max_line_width = current_line_width;
            }
            current_line_width = 0;
            continue;
        }

        if (codepoint == 0x1Eu || codepoint == 0x00A7u) {
            if (remaining >= 1) {
                char fmt = *src;
                if (fmt == 'l' || fmt == 'L') {
                    bold = 1;
                } else if (fmt == 'r' || fmt == 'R') {
                    bold = 0;
                }
            }
        }

        if (w > 0) {
            current_line_width += w;
            if (bold) {
                current_line_width += 1;
            }
        }
    }

    float f_max = static_cast<float>(max_line_width) * scale;
    float f_cur = static_cast<float>(current_line_width) * scale;
    int s_max = static_cast<int>(f_max);
    int s_cur = static_cast<int>(f_cur);
    return (s_max > s_cur) ? s_max : s_cur;
}

int font_fast_install_hooks() {
    s_font_hook.target = SEAM_TextWidth;
    s_font_hook.replacement = reinterpret_cast<u32>(font_fast_getTextWidth);
    s_font_hook.expected[0] = 0xE92D4FF0u;
    s_font_hook.expected[1] = 0xE3A04000u;
    if (s->host.install_hook(&s_font_hook)) {
        return -80;
    }

    s_utf8_hook.target = SEAM_utf8_decode_char;
    s_utf8_hook.replacement = reinterpret_cast<u32>(numc3ds_utf8_decode_char);
    s_utf8_hook.expected[0] = 0xE3510000u;
    s_utf8_hook.expected[1] = 0xE3E03000u;
    if (s->host.install_hook(&s_utf8_hook)) {
        return -81;
    }

    return 0;
}
