#include "ui_immediate_mesh_cache.h"
#include "../../hook_manager.h"
#include "../../seams.h"
#include "../../state.h"
#include "../../rt.h"
#include <algorithm>

enum {
    CACHE_ENTRIES = 128,
    CACHE_BUCKETS = 256,
    INLINE_VERTEX_BYTES = 4 * 20,
    MAX_VERTICES = 36,
    MAX_VERTEX_BYTES = MAX_VERTICES * 20,
    MESH_WORDS = 100 / 4,
    DRAW_MODE = 0x2C,
    INDEX_COUNT = 0x30,
    ATTRIBUTES = 0x34,
    VERTEX_STRIDE = 0x38,
    CAPTURE_DISABLED = 0xD1,
    DISCARD = 0xD2,
    VERTEX_COUNT = 0xE4,
    TESSELLATING = 0xE8,
    PRIMITIVE = 0xE9,
    DEFERRED_INDICES = 0xEC,
    INDEX_DATA_BYTES = 0x104,
    VERTEX_DATA = 0x110,
    VERTEX_DATA_BYTES = 0x114,
};

struct CachedMesh {
    u32 mesh[MESH_WORDS];
    u32 hash;
    u32 last_use;
    u32 *overflow;
    u16 bytes;
    u8 attributes;
    u8 vertices;
    u8 next;
    u8 mode;
    u8 primitive;
    u8 ready;
    u32 data[INLINE_VERTEX_BYTES / 4];
};
static_assert(sizeof(CachedMesh) == 200);
static_assert(CACHE_ENTRIES <= 255 && MAX_VERTEX_BYTES <= 65535 && MAX_VERTICES <= 255);

constinit static NuMC3DS_Hook draw_hook{}, immediate_hook{}, two_textures_hook{}, three_textures_hook{};
constinit static CachedMesh *entries{};
constinit static u8 buckets[CACHE_BUCKETS]{};
constinit static u32 candidates[CACHE_ENTRIES]{};
constinit static u32 candidate_frames[CACHE_ENTRIES]{};
constinit static u8 candidate_valid[CACHE_ENTRIES]{};
constinit static u8 candidate_frames_seen[CACHE_ENTRIES]{};
constinit static u32 generation{};
constinit static int drawing{};
constinit static int invalidate_pending{};

static int same_words(const u32 *left, const u32 *right, unsigned size) {
    for (unsigned i = 0; i < size; i++) {
        if (left[i] != right[i]) {
            return 0;
        }
    }
    return 1;
}

static unsigned bucket_for(u32 hash) {
    return (hash ^ (hash >> 8) ^ (hash >> 16) ^ (hash >> 24)) & (CACHE_BUCKETS - 1);
}

static void release(CachedMesh *entry) {
    if (entry->ready) {
        u8 *link = &buckets[bucket_for(entry->hash)];
        u8 index = static_cast<u8>(entry - entries + 1);
        while (*link && *link != index) {
            link = &entries[*link - 1].next;
        }
        if (*link) {
            *link = entry->next;
        }
    }
    if (entry->ready) {
        (reinterpret_cast<void (*)(void *)>(SEAM_Mesh_dtor))(entry->mesh);
    }
    if (entry->overflow) {
        s->host.heap_free(entry->overflow);
    }
    zero(entry, sizeof(*entry));
}

void ui_immediate_mesh_cache_invalidate() {
    if (drawing) {
        invalidate_pending = 1;
        return;
    }
    zero(candidate_valid, sizeof(candidate_valid));
    if (entries) {
        for (unsigned i = 0; i < CACHE_ENTRIES; i++) {
            release(&entries[i]);
        }
        s->host.heap_free(entries);
        entries = nullptr;
    }
    zero(buckets, sizeof(buckets));
    generation = 0;
}

static u32 geometry_hash(const u32 *data, unsigned bytes, unsigned attributes, unsigned vertices, unsigned mode,
                         unsigned primitive) {
    u32 hash = 2166136261u;
    for (unsigned i = 0; i < bytes / 4; i++) {
        hash = (hash ^ data[i]) * 16777619u;
    }
    hash = (hash ^ bytes) * 16777619u;
    hash = (hash ^ attributes) * 16777619u;
    hash = (hash ^ vertices) * 16777619u;
    hash = (hash ^ mode) * 16777619u;
    return (hash ^ primitive) * 16777619u;
}

static CachedMesh *find(const u32 *data, unsigned bytes, unsigned attributes, unsigned vertices, unsigned mode,
                        unsigned primitive, u32 hash) {
    unsigned inline_bytes = std::min<unsigned>(bytes, INLINE_VERTEX_BYTES);
    for (u8 index = buckets[bucket_for(hash)]; index; index = entries[index - 1].next) {
        CachedMesh *entry = &entries[index - 1];
        if (entry->ready && entry->hash == hash && entry->bytes == bytes && entry->attributes == attributes &&
            entry->vertices == vertices && entry->mode == mode && entry->primitive == primitive &&
            same_words(entry->data, data, inline_bytes / 4) &&
            (bytes <= INLINE_VERTEX_BYTES ||
             same_words(entry->overflow, data + INLINE_VERTEX_BYTES / 4, (bytes - INLINE_VERTEX_BYTES) / 4))) {
            return entry;
        }
    }
    return nullptr;
}

static CachedMesh *replacement() {
    CachedMesh *oldest = entries;
    for (unsigned i = 0; i < CACHE_ENTRIES; i++) {
        CachedMesh *entry = &entries[i];
        if (!entry->ready) {
            return entry;
        }
        if (generation - entry->last_use > generation - oldest->last_use) {
            oldest = entry;
        }
    }
    return oldest;
}

static void render_mesh(void *mesh, void *material, void *const *textures, unsigned count) {
    if (!count) {
        (reinterpret_cast<void (*)(void *, void *, int, int)>(SEAM_Mesh_render))(mesh, material, 0, 0);
    } else if (count == 1) {
        (reinterpret_cast<void (*)(void *, void *, void *, int, int)>(SEAM_Mesh_renderTextured))(mesh, material,
                                                                                                 textures[0], 0, 0);
    } else if (count == 2) {
        (reinterpret_cast<void (*)(void *, void *, void *, void *, int, int)>(SEAM_Mesh_renderTwoTextures))(
            mesh, material, textures[0], textures[1], 0, 0);
    } else {
        (reinterpret_cast<void (*)(void *, void *, void *, void *, void *, int, int)>(SEAM_Mesh_renderThreeTextures))(
            mesh, material, textures[0], textures[1], textures[2], 0, 0);
    }
}

static int draw_cached(void *tessellator, void *material, void *const *textures, unsigned texture_count) {
    const u8 *tess = static_cast<const u8 *>(tessellator);
    unsigned vertices = *reinterpret_cast<const u32 *>(tess + VERTEX_COUNT);
    unsigned bytes = *reinterpret_cast<const u32 *>(tess + VERTEX_DATA_BYTES);
    unsigned attributes = *reinterpret_cast<const u32 *>(tess + ATTRIBUTES);
    unsigned stride = attributes == 3 || attributes == 9 ? 16 : 20;
    const u32 *data = *reinterpret_cast<const u32 *const *>(tess + VERTEX_DATA);
    if (drawing || tessellator != reinterpret_cast<void *>(SEAM_UiTessellator) || !tess[TESSELLATING] ||
        tess[CAPTURE_DISABLED] || tess[DISCARD] || *reinterpret_cast<const u32 *>(tess + DEFERRED_INDICES) ||
        *reinterpret_cast<const u32 *>(tess + INDEX_COUNT) || *reinterpret_cast<const u32 *>(tess + INDEX_DATA_BYTES) ||
        !vertices || vertices > MAX_VERTICES || !bytes || bytes > MAX_VERTEX_BYTES || !data ||
        (reinterpret_cast<u32>(data) & 3u) || (bytes & 3u) ||
        (attributes != 3 && attributes != 9 && attributes != 11 && attributes != 25) ||
        *reinterpret_cast<const u32 *>(tess + VERTEX_STRIDE) != stride || bytes != vertices * stride) {
        return 0;
    }
    unsigned mode = tess[DRAW_MODE], primitive = tess[PRIMITIVE];
    u32 hash = geometry_hash(data, bytes, attributes, vertices, mode, primitive);
    CachedMesh *entry = entries ? find(data, bytes, attributes, vertices, mode, primitive, hash) : nullptr;
    int found = entry != nullptr;
    if (!found) {
        unsigned slot = (hash ^ (hash >> 16)) & (CACHE_ENTRIES - 1);
        if (!candidate_valid[slot] || candidates[slot] != hash) {
            candidates[slot] = hash;
            candidate_frames[slot] = *reinterpret_cast<const u32 *>(SEAM_GlobalRenderedFrameCounter);
            candidate_valid[slot] = 1;
            candidate_frames_seen[slot] = 1;
            return 0;
        }
        u32 frame = *reinterpret_cast<const u32 *>(SEAM_GlobalRenderedFrameCounter);
        if (candidate_frames[slot] == frame) {
            return 0;
        }
        candidate_frames[slot] = frame;
        if (candidate_frames_seen[slot] < 2) {
            candidate_frames_seen[slot]++;
            return 0;
        }
        candidate_valid[slot] = 0;
        if (!entries) {
            entries = static_cast<CachedMesh *>(s->host.heap_alloc(CACHE_ENTRIES * sizeof(*entries)));
            if (!entries) {
                return 0;
            }
            zero(entries, CACHE_ENTRIES * sizeof(*entries));
        }
        u32 *overflow = nullptr;
        if (bytes > INLINE_VERTEX_BYTES) {
            overflow = static_cast<u32 *>(s->host.heap_alloc(bytes - INLINE_VERTEX_BYTES));
            if (!overflow) {
                return 0;
            }
            cp(overflow, data + INLINE_VERTEX_BYTES / 4, bytes - INLINE_VERTEX_BYTES);
        }
        entry = replacement();
        release(entry);
        entry->overflow = overflow;
        entry->hash = hash;
        entry->bytes = static_cast<u16>(bytes);
        entry->attributes = static_cast<u8>(attributes);
        entry->vertices = static_cast<u8>(vertices);
        entry->mode = static_cast<u8>(mode);
        entry->primitive = static_cast<u8>(primitive);
        cp(entry->data, data, std::min<unsigned>(bytes, INLINE_VERTEX_BYTES));
    }
    drawing = 1;
    if (!found) {
        /* cached native meshes upload immediately, the immediate-draw flag
           borrows the tessellator's scratch bytes only until the next draw */
        (reinterpret_cast<void (*)(void *, void *, int, int)>(SEAM_Tessellator_end))(entry->mesh, tessellator, 0, 0);
    }
    render_mesh(entry->mesh, material, textures, texture_count);
    (reinterpret_cast<void (*)(void *)>(SEAM_Tessellator_resetAfterDraw))(tessellator);
    entry->last_use = ++generation;
    if (!found) {
        if ((reinterpret_cast<int (*)(const void *)>(SEAM_Mesh_isReadyToRender))(entry->mesh)) {
            entry->ready = 1;
            unsigned bucket = bucket_for(hash);
            entry->next = buckets[bucket];
            buckets[bucket] = static_cast<u8>(entry - entries + 1);
        } else {
            (reinterpret_cast<void (*)(void *)>(SEAM_Mesh_dtor))(entry->mesh);
            release(entry);
        }
    }
    drawing = 0;
    if (invalidate_pending) {
        invalidate_pending = 0;
        ui_immediate_mesh_cache_invalidate();
    }
    return 1;
}

static void draw_immediate(void *tessellator, void *material) {
    if (!draw_cached(tessellator, material, nullptr, 0)) {
        (reinterpret_cast<void (*)(void *, void *)>(immediate_hook.trampoline))(tessellator, material);
    }
}

static void draw(void *tessellator, void *material, void *texture) {
    void *textures[] = {texture};
    if (!draw_cached(tessellator, material, textures, 1)) {
        (reinterpret_cast<void (*)(void *, void *, void *)>(draw_hook.trampoline))(tessellator, material, texture);
    }
}

static void draw_two_textures(void *tessellator, void *material, void *first, void *second) {
    void *textures[] = {first, second};
    if (!draw_cached(tessellator, material, textures, 2)) {
        (reinterpret_cast<void (*)(void *, void *, void *, void *)>(two_textures_hook.trampoline))(
            tessellator, material, first, second);
    }
}

static void draw_three_textures(void *tessellator, void *material, void *first, void *second, void *third) {
    void *textures[] = {first, second, third};
    if (!draw_cached(tessellator, material, textures, 3)) {
        (reinterpret_cast<void (*)(void *, void *, void *, void *, void *)>(three_textures_hook.trampoline))(
            tessellator, material, first, second, third);
    }
}

int ui_immediate_mesh_cache_install() {
    int result =
        hook_install_layer_pair(&draw_hook, SEAM_Tessellator_drawMaterialTexture, draw, 0xE92D4070u, 0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&immediate_hook, SEAM_Tessellator_drawImmediate, draw_immediate, 0xE92D4030u,
                                     0xE1A04000u);
    if (result) {
        return result;
    }
    result = hook_install_layer_pair(&two_textures_hook, SEAM_Tessellator_drawTwoTextures, draw_two_textures,
                                     0xE92D40F0u, 0xE1A04000u);
    if (result) {
        return result;
    }
    return hook_install_layer_pair(&three_textures_hook, SEAM_Tessellator_drawThreeTextures, draw_three_textures,
                                   0xE92D40F0u, 0xE1A04000u);
}
