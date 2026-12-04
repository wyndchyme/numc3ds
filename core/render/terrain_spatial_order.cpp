#include "terrain_spatial_order.h"
#include "chunk_layer_queue.h"
#include "../state.h"
#include "render_chunk_access.h"

enum { FACE_GROUPS = 7, BUCKETS = 64, QUAD_INDICES = 6, MAX_SCRATCH_BYTES = 64 * 1024 };

struct IndexSpan {
    u16 *data;
    unsigned count;
};

struct VertexBuffer {
    const u8 *vertices;
    unsigned count, stride;
};

static int read_list(const u8 *list, IndexSpan *span) {
    unsigned bytes = *reinterpret_cast<const unsigned *>(list + 4);
    span->data = *reinterpret_cast<u16 *const *>(list);
    span->count = bytes / sizeof(u16);
    return bytes <= *reinterpret_cast<const unsigned *>(list + 8) && !(bytes % (QUAD_INDICES * sizeof(u16))) &&
           (!bytes || (span->data && !(reinterpret_cast<unsigned>(span->data) & 1u)));
}

static unsigned read_spans(const u8 *header, int current, unsigned layer, IndexSpan *spans) {
    if (current == static_cast<int>(layer)) {
        unsigned count = 0;
        for (unsigned face = 0; face < FACE_GROUPS; face++) {
            if (!read_list(header + 0x10 + face * 0x10, &spans[face]) ||
                spans[face].count > MAX_SCRATCH_BYTES / sizeof(u16) - count) {
                return 0;
            }
            count += spans[face].count;
        }
        return count;
    }
    IndexSpan prefix;
    if (!read_list(header, &prefix)) {
        return 0;
    }
    const unsigned *range = reinterpret_cast<const unsigned *>(header + 0x80 + layer * 8);
    unsigned start = range[0], count = range[1];
    if (start > prefix.count || count > prefix.count - start || count > MAX_SCRATCH_BYTES / sizeof(u16) ||
        start % QUAD_INDICES || count % QUAD_INDICES || !count) {
        return 0;
    }
    spans[0] = (IndexSpan){prefix.data + start, count};
    for (unsigned face = 1; face < FACE_GROUPS; face++) {
        spans[face] = (IndexSpan){};
    }
    return count;
}

static unsigned quad_bucket(const VertexBuffer *vertices, const u16 *quad) {
    const float *first = reinterpret_cast<const float *>(vertices->vertices + quad[0] * vertices->stride);
    const float *last = reinterpret_cast<const float *>(vertices->vertices + quad[5] * vertices->stride);
    unsigned key = 0;
    for (unsigned axis = 0; axis < 3; axis++) {
        float cell = (first[axis] + last[axis]) * 0.125f;
        if (!__builtin_isfinite(cell)) {
            return BUCKETS;
        }
        unsigned coordinate = cell <= 0.0f ? 0 : cell >= 3.0f ? 3 : static_cast<unsigned>(cell);
        key |= (coordinate & 1u) << axis;
        key |= (coordinate & 2u) << (axis + 2);
    }
    return key;
}

static void order_spans(const VertexBuffer *vertices, IndexSpan *spans, u16 **scratch, unsigned capacity) {
    unsigned offsets[BUCKETS] = {};
    unsigned previous = 0;
    int sorted = 1;
    for (unsigned face = 0; face < FACE_GROUPS; face++) {
        const IndexSpan *span = &spans[face];
        for (unsigned index = 0; index < span->count; index += QUAD_INDICES) {
            const u16 *quad = span->data + index;
            for (unsigned vertex = 0; vertex < QUAD_INDICES; vertex++) {
                if (quad[vertex] >= vertices->count) {
                    return;
                }
            }
            unsigned key = quad_bucket(vertices, quad);
            if (key == BUCKETS) {
                return;
            }
            sorted &= key >= previous;
            previous = key;
            offsets[key] += QUAD_INDICES;
        }
    }
    if (sorted) {
        return;
    }
    if (!*scratch) {
        *scratch = static_cast<u16 *>(s->host.heap_alloc(capacity * sizeof(u16)));
        if (!*scratch) {
            return;
        }
    }
    unsigned cursor = 0;
    for (unsigned key = 0; key < BUCKETS; key++) {
        unsigned count = offsets[key];
        offsets[key] = cursor;
        cursor += count;
    }
    for (unsigned face = 0; face < FACE_GROUPS; face++) {
        const IndexSpan *span = &spans[face];
        for (unsigned index = 0; index < span->count; index += QUAD_INDICES) {
            const u16 *quad = span->data + index;
            unsigned key = quad_bucket(vertices, quad);
            cp(*scratch + offsets[key], quad, QUAD_INDICES * sizeof(u16));
            offsets[key] += QUAD_INDICES;
        }
    }
    cursor = 0;
    for (unsigned face = 0; face < FACE_GROUPS; face++) {
        IndexSpan *span = &spans[face];
        if (span->count) {
            cp(span->data, *scratch + cursor, span->count * sizeof(u16));
            cursor += span->count;
        }
    }
}

void terrain_spatial_order_apply(void *chunk) {
    const u8 *builder = static_cast<const u8 *>(static_cast<const RenderChunkView *>(chunk)->builder);
    const u8 *block_tess = builder ? *reinterpret_cast<const u8 *const *>(builder + 0x14) : nullptr;
    const u8 *tess = block_tess ? *reinterpret_cast<const u8 *const *>(block_tess + 0x2EC) : nullptr;
    if (!tess || !tess[0xE8] || tess[0xE9] != 1 || tess[0xD1] || tess[0xD2] ||
        *reinterpret_cast<const u8 *const *>(tess + 0xEC) != builder + 0x50) {
        return;
    }
    VertexBuffer vertices = {*reinterpret_cast<const u8 *const *>(tess + 0x110),
                             *reinterpret_cast<const unsigned *>(tess + 0xE4),
                             *reinterpret_cast<const unsigned *>(tess + 0x38)};
    if (!vertices.vertices || reinterpret_cast<unsigned>(vertices.vertices) & 3u || vertices.stride < 12 ||
        vertices.stride & 3u || !vertices.count ||
        vertices.count > *reinterpret_cast<const unsigned *>(tess + 0x114) / vertices.stride) {
        return;
    }
    const u8 *header = builder + 0x50;
    int current = *reinterpret_cast<const s8 *>(tess + 0xFC);
    /* these combined alpha-tested layers render every face and write depth */
    static const u8 layers[] = {5, 6, 8};
    IndexSpan spans[FACE_GROUPS];
    unsigned maximum = 0;
    for (unsigned i = 0; i < sizeof(layers); i++) {
        unsigned layer = layers[i];
        if (!reinterpret_cast<const u8 *>(SEAM_RenderChunk_mergedLayers)[layer] ||
            !chunk_layer_queue_count(builder, layer)) {
            continue;
        }
        unsigned count = read_spans(header, current, layer, spans);
        maximum = count > maximum ? count : maximum;
    }
    if (maximum <= QUAD_INDICES) {
        return;
    }
    u16 *scratch = nullptr;
    for (unsigned i = 0; i < sizeof(layers); i++) {
        unsigned layer = layers[i];
        if (reinterpret_cast<const u8 *>(SEAM_RenderChunk_mergedLayers)[layer] &&
            chunk_layer_queue_count(builder, layer) && read_spans(header, current, layer, spans)) {
            order_spans(&vertices, spans, &scratch, maximum);
        }
    }
    if (scratch) {
        s->host.heap_free(scratch);
    }
}
