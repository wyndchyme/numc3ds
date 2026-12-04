#include "terrain_draw_order.h"
#include "render_camera_view.h"
#include "../state.h"
#include "../resource_lifecycle.h"
#include "../../diagnostics/terrain_render_timing.h"

struct DrawEntry {
    void *chunk;
    float distance;
};

constinit static DrawEntry *scratch{};
constinit static unsigned capacity{}, resource_epoch{};

static int reserve(unsigned count) {
    if (count <= capacity) {
        return 1;
    }
    if (count > ~0u / (2 * sizeof(*scratch))) {
        return 0;
    }
    DrawEntry *next = static_cast<DrawEntry *>(s->host.heap_alloc(count * 2 * sizeof(*next)));
    if (!next) {
        return 0;
    }
    if (scratch) {
        s->host.heap_free(scratch);
    }
    scratch = next;
    capacity = count;
    return 1;
}

static void sort(void **chunks, unsigned count, const float *eye) {
    if (count < 2 || !reserve(count)) {
        return;
    }
    bool ordered = true;
    float previous_distance = 0.f;
    for (unsigned i = 0; i < count; i++) {
        const int *position = reinterpret_cast<const int *>(static_cast<const unsigned char *>(chunks[i]) + 8);
        float x = static_cast<float>(position[0]) + 8.0f - eye[0];
        float y = static_cast<float>(position[1]) + 8.0f - eye[1];
        float z = static_cast<float>(position[2]) + 8.0f - eye[2];
        const float distance = x * x + y * y + z * z;
        ordered &= distance >= previous_distance;
        previous_distance = distance;
        scratch[i] = (DrawEntry){chunks[i], distance};
    }
    terrain_render_timing_sort(count, ordered);
    if (ordered) {
        return;
    }
    DrawEntry *input = scratch, *output = scratch + capacity;
    for (unsigned width = 1; width < count; width *= 2) {
        for (unsigned start = 0; start < count; start += 2 * width) {
            unsigned middle = start + width < count ? start + width : count;
            unsigned end = middle + width < count ? middle + width : count;
            unsigned left = start, right = middle;
            for (unsigned i = start; i < end; i++) {
                if (right < end && (left == middle || input[right].distance < input[left].distance)) {
                    output[i] = input[right++];
                } else {
                    output[i] = input[left++];
                }
            }
        }
        DrawEntry *temporary = input;
        input = output;
        output = temporary;
    }
    for (unsigned i = 0; i < count; i++) {
        chunks[i] = input[i].chunk;
    }
}

void terrain_draw_order_prepare(void *camera) {
    unsigned epoch = resource_lifecycle_epoch();
    if (resource_epoch != epoch) {
        if (scratch) {
            s->host.heap_free(scratch);
            scratch = nullptr;
        }
        capacity = 0;
        resource_epoch = epoch;
    }
    const unsigned char *bytes = static_cast<const unsigned char *>(camera);
    const float *eye = render_camera_culling_position(camera);
    for (unsigned axis = 0; axis < 3; axis++) {
        if (!__builtin_isfinite(eye[axis])) {
            return;
        }
    }
    /* Alpha-tested passes write depth, Blended water keeps native ordering */
    static const unsigned char passes[] = {0, 2, 3, 6, 10, 11, 12};
    for (unsigned i = 0; i < sizeof(passes); i++) {
        const unsigned *queue = reinterpret_cast<const unsigned *>(bytes + 0x3C + passes[i] * 12);
        if (queue[1] >= queue[0] && queue[2] >= queue[1] && !((queue[1] - queue[0]) & 3u)) {
            sort(reinterpret_cast<void **>(queue[0]), (queue[1] - queue[0]) / sizeof(void *), eye);
        }
    }
}
