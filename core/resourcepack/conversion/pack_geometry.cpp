#include "pack_geometry.h"
#include "../../state.h"

enum { GEOMETRY_MAX_DIMENSION = 1024 };

static u32 next_pixel(const u32 *available, u32 index, u32 end, int opaque) {
    while (index < end) {
        u32 word = available[index >> 5];
        if (!opaque) {
            word = ~word;
        }
        word &= ~0u << (index & 31u);
        if (word) {
            u32 found = (index & ~31u) + __builtin_ctz(word);
            return found < end ? found : end;
        }
        index = (index & ~31u) + 32u;
    }
    return end;
}

static u32 span_mask(u32 index, u32 length) {
    u32 count = 32u - (index & 31u);
    if (count > length) {
        count = length;
    }
    return (count == 32u ? ~0u : (1u << count) - 1u) << (index & 31u);
}

static int span_available(const u32 *available, u32 index, u32 length) {
    while (length) {
        u32 mask = span_mask(index, length);
        if ((available[index >> 5] & mask) != mask) {
            return 0;
        }
        u32 count = 32u - (index & 31u);
        if (count > length) {
            count = length;
        }
        index += count;
        length -= count;
    }
    return 1;
}

static void cover_rectangle(u32 *available, u32 stride, u32 index, u32 width, u32 height) {
    for (u32 row = 0; row < height; row++, index += stride) {
        u32 at = index;
        u32 length = width;
        while (length) {
            available[at >> 5] &= ~span_mask(at, length);
            u32 count = 32u - (at & 31u);
            if (count > length) {
                count = length;
            }
            at += count;
            length -= count;
        }
    }
}

int pack_geometry_generate(const PackTexture *texture, PackGeometryEmitFn emit, void *context, u32 *count) {
    u32 rectangles = 0;
    int success = 1;
    if (count) {
        *count = 0;
    }
    if (!texture || !texture->pixels || !texture->width || !texture->height ||
        texture->width > GEOMETRY_MAX_DIMENSION || texture->height > GEOMETRY_MAX_DIMENSION) {
        return 0;
    }
    u32 pixel_count;
    pixel_count = texture->width * texture->height;
    u32 coverage_bytes;
    coverage_bytes = ((pixel_count + 31u) / 32u) * sizeof(u32);
    u32 *available;
    available = static_cast<u32 *>(s->host.heap_alloc(coverage_bytes));
    if (!available) {
        return 0;
    }
    zero(available, coverage_bytes);
    /* tessellate alpha > 1; clear covered bits so later rows can skip whole words */
    for (u32 index = 0; index < pixel_count; index++) {
        if (texture->pixels[index * 4u + 3u] > 1u) {
            available[index >> 5] |= 1u << (index & 31u);
        }
    }
    for (u32 y = 0; y < texture->height; y++) {
        u32 first = y * texture->width;
        u32 end = first + texture->width;
        for (u32 index = next_pixel(available, first, end, 1); index < end;
             index = next_pixel(available, index, end, 1)) {
            PackGeometryRectangle rectangle;
            u32 x = index - first;
            u32 width = next_pixel(available, index, end, 0) - index;
            u32 height = 1;
            while (y + height < texture->height && span_available(available, index + height * texture->width, width)) {
                height++;
            }
            cover_rectangle(available, texture->width, index, width, height);
            index += width;
            rectangle.x = x;
            rectangle.y = y;
            rectangle.width = width;
            rectangle.height = height;
            rectangle.reserved[0] = 0;
            rectangle.reserved[1] = 0;
            if (emit && !emit(context, &rectangle)) {
                success = 0;
                goto cleanup;
            }
            rectangles++;
        }
    }
cleanup:
    s->host.heap_free(available);
    if (count) {
        *count = rectangles;
    }
    return success;
}
