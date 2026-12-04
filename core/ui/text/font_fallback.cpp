#include "ui/framework/ui_resource_views.h"
#include "ui_heap.h"
#include "font_fallback.h"
#include "font_mesh.h"
#include "state.h"

enum {
    GLYPH_NODE_CODEPOINT = 0x10,
    GLYPH_NODE_METRICS = 0x14,
    FONT_SCALE = 0x2C4,
};

enum { FONT_SIZE = 0x2c8 };

using BuildText = void (*)(FontText *, void *, const u32 *, const Color *, unsigned, int);
using FontConstruct = void *(*)(void *, const void *, const u32 *, void *);
using FontLoad = int (*)(void *);
using FontDestruct = void (*)(void *);

struct FontPage {
    FontPage *next;
    void *owner;
    void *font;
};

constinit static FontPage *pages{};
constinit static NuMC3DS_Hook build_hook{}, load_hook{}, destruct_hook{};
constinit static unsigned generation{};
constinit static int constructing{};

/* the native glyph map uses a header sentinel as its end iterator */
static const int *lookup(void *font, unsigned codepoint) {
    u8 *header = static_cast<u8 *>((static_cast<UiFontView *>(font))->glyph_tree);
    u8 *node = header ? *reinterpret_cast<u8 **>(header + 4) : nullptr;
    u8 *candidate = header;
    while (node) {
        if (*reinterpret_cast<unsigned *>(node + GLYPH_NODE_CODEPOINT) < codepoint) {
            node = *reinterpret_cast<u8 **>(node + 12);
        } else {
            candidate = node;
            node = *reinterpret_cast<u8 **>(node + 8);
        }
    }
    return candidate && candidate != header &&
                   *reinterpret_cast<unsigned *>(candidate + GLYPH_NODE_CODEPOINT) == codepoint
               ? reinterpret_cast<const int *>(candidate + GLYPH_NODE_METRICS)
               : nullptr;
}

static int paged_glyph(const int *glyph) {
    /* generated placeholders keep height and advance for native text layout */
    return glyph && glyph[2] == 0 && glyph[3] > 0;
}

unsigned font_fallback_generation() {
    return generation;
}

void *font_fallback_font(void *font) {
    for (FontPage *page = pages; page; page = page->next) {
        if (page->owner == font) {
            return page->font;
        }
    }
    const char *path = (static_cast<UiFontView *>(font))->path;
    if (!streq(path, "3ds/font/mc_10") && !streq(path, "3ds/font/mc_20")) {
        return nullptr;
    }
    char fallback_path[40];
    copy_text(fallback_path, path, sizeof(fallback_path) - 1);
    append_text_checked(fallback_path, sizeof(fallback_path), "_fallback");
    FontPage *page = static_cast<FontPage *>(ui_heap_alloc(sizeof(*page)));
    if (!page) {
        return nullptr;
    }
    page->font = (reinterpret_cast<GameAllocWithSelector>(SEAM_Heap_allocWithSelector))(
        FONT_SIZE, reinterpret_cast<void *>(SEAM_game_alloc_selector));
    if (!page->font) {
        ui_heap_free(page);
        return nullptr;
    }
    u32 location;
    make_str(&location, fallback_path);
    /* font construction calls load_font, so suppress invalidation during that call */
    constructing = 1;
    (reinterpret_cast<FontConstruct>(SEAM_Font_ctor))(
        page->font, static_cast<u8 *>((static_cast<UiFontView *>(font))->constructor_context), &location,
        (static_cast<UiFontView *>(font))->texture_group);
    constructing = 0;
    drop_str(&location);
    if ((static_cast<UiFontView *>(page->font))->language != (static_cast<UiFontView *>(font))->language) {
        (static_cast<UiFontView *>(page->font))->language = (static_cast<UiFontView *>(font))->language;
        (reinterpret_cast<FontLoad>(load_hook.trampoline))(page->font);
    }
    page->owner = font;
    page->next = pages;
    pages = page;
    return page->font;
}

const int *font_fallback_glyph(void *font, unsigned codepoint, void **glyph_font) {
    *glyph_font = font;
    const int *glyph = lookup(font, codepoint);
    if (!paged_glyph(glyph)) {
        return glyph;
    }
    void *fallback = font_fallback_font(font);
    if (!fallback) {
        return glyph;
    }
    *glyph_font = fallback;
    return lookup(fallback, codepoint);
}

static void release_page(void *font) {
    FontPage **link = &pages;
    while (*link && (*link)->owner != font) {
        link = &(*link)->next;
    }
    if (!*link) {
        return;
    }
    FontPage *page = *link;
    *link = page->next;
    (reinterpret_cast<FontDestruct>(destruct_hook.trampoline))(page->font);
    (reinterpret_cast<FontDestruct>(SEAM_operator_delete))(page->font);
    ui_heap_free(page);
}

static int load_font(void *font) {
    if (!constructing) {
        ++generation;
        release_page(font);
    }
    return (reinterpret_cast<FontLoad>(load_hook.trampoline))(font);
}

static void destruct_font(void *font) {
    ++generation;
    release_page(font);
    (reinterpret_cast<FontDestruct>(destruct_hook.trampoline))(font);
}

static int needs_fallback(void *font, const u32 *text) {
    const char *bytes = *reinterpret_cast<const char *const *>(text);
    int remaining = *reinterpret_cast<const int *>(bytes - 4);
    while (remaining > 0) {
        if (static_cast<u8>(*bytes) < 128) {
            ++bytes;
            --remaining;
            continue;
        }
        u32 codepoint;
        int consumed =
            (reinterpret_cast<int (*)(const char *, int, u32 *)>(SEAM_utf8_decode_char))(bytes, remaining, &codepoint);
        if (consumed <= 0) {
            break;
        }
        if (paged_glyph(lookup(font, codepoint))) {
            return 1;
        }
        bytes += consumed;
        remaining -= consumed;
    }
    return 0;
}

static void build_text(FontText *result, void *font, const u32 *text, const Color *color, unsigned literal,
                       int cursor) {
    BuildText build = reinterpret_cast<BuildText>(build_hook.trampoline);
    void *fallback = needs_fallback(font, text) ? font_fallback_font(font) : nullptr;
    if (fallback) {
        cp(static_cast<u8 *>(fallback) + 8, static_cast<u8 *>(font) + 8, 0x28);
        *reinterpret_cast<float *>(static_cast<u8 *>(fallback) + FONT_SCALE) = (static_cast<UiFontView *>(font))->scale;
    }
    build(result, font, text, color, literal, cursor);
    if (fallback) {
        /* both atlases join the native text cache, so cached draws use one layout */
        FontText extra;
        build(&extra, fallback, text, color, literal, -1);
        /* keep primary text if the combined mesh allocation fails */
        static_cast<void>(font_mesh_append(result, &extra));
        font_mesh_destroy(&extra);
    }
}

int font_fallback_install() {
    build_hook.target = SEAM_Font_buildRenderText;
    build_hook.replacement = reinterpret_cast<u32>(build_text);
    build_hook.expected[0] = 0xe92d4fffu;
    build_hook.expected[1] = 0xe1a04001u;
    load_hook.target = SEAM_Font_loadGlyphMetadata;
    load_hook.replacement = reinterpret_cast<u32>(load_font);
    load_hook.expected[0] = 0xe92d4ff0u;
    load_hook.expected[1] = 0xe1a05000u;
    destruct_hook.target = SEAM_Font_dtor;
    destruct_hook.replacement = reinterpret_cast<u32>(destruct_font);
    destruct_hook.expected[0] = 0xe92d4030u;
    destruct_hook.expected[1] = 0xe1a04000u;
    return s->host.install_hook(&build_hook) || s->host.install_hook(&load_hook) || s->host.install_hook(&destruct_hook)
               ? -161
               : 0;
}
