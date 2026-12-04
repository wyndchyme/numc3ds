#include <atomic>
#include "light_audit.h"
#include "sd_logger.h"
#include "../core/state.h"
#include "../core/seams.h"
#include "../core/util/string_util.h"
#include "../core/world/chunk/level_chunk_storage.h"

enum {
    CHUNK_X = 0x20,
    CHUNK_Z = 0x24,
    CHUNK_STATE = 0x38,
    CHUNK_DEFAULT_SKY = 0xB44,
    CHUNK_HEIGHTMAP = 0x580, /* short per column, index x + z * 16 */
    SECTION_LIGHT = 0x1800,
    LINE_CAPACITY = 300
};

struct LightAuditSample {
    int x, y, z, height, state, has_section, has_light;
    unsigned sky;
};

constinit static std::atomic<u32> reads{};
constinit static std::atomic<u32> dark{};
constinit static std::atomic<u32> have_sample{};
constinit static LightAuditSample sample{};

void light_audit_check(const void *chunk, const int *position, unsigned sky) {
    const unsigned char *bytes = static_cast<const unsigned char *>(chunk);
    unsigned char max_light = *reinterpret_cast<const unsigned char *>(SEAM_Light_maxLight);
    if (sky >= max_light || bytes[CHUNK_DEFAULT_SKY] <= *reinterpret_cast<const unsigned char *>(SEAM_Light_minLight)) {
        return;
    }
    unsigned column = (static_cast<unsigned>(position[0]) & 15u) + ((static_cast<unsigned>(position[2]) & 15u) << 4);
    int height = reinterpret_cast<const short *>(bytes + CHUNK_HEIGHTMAP)[column];
    if (position[1] < height) {
        return;
    }
    std::atomic_fetch_add_explicit(&reads, 1, std::memory_order_relaxed);
    if (sky == 0) {
        std::atomic_fetch_add_explicit(&dark, 1, std::memory_order_relaxed);
    }
    if (!std::atomic_load_explicit(&have_sample, std::memory_order_relaxed)) {
        const unsigned char *section = reinterpret_cast<const unsigned char *>(
            level_chunk_subchunk(chunk, static_cast<unsigned>(position[1]) >> 4));
        LightAuditSample next = {position[0],
                                 position[1],
                                 position[2],
                                 height,
                                 *reinterpret_cast<const int *>(bytes + CHUNK_STATE),
                                 section != nullptr,
                                 section && *reinterpret_cast<void *const *>(section + SECTION_LIGHT) != nullptr,
                                 sky};
        sample = next;
        std::atomic_store_explicit(&have_sample, 1, std::memory_order_relaxed);
    }
}

static void field(char *line, unsigned *length, const char *name, int value) {
    append(line, LINE_CAPACITY, length, name);
    append_int(line, LINE_CAPACITY, length, value);
}

void light_audit_report() {
    unsigned count = std::atomic_exchange_explicit(&reads, 0, std::memory_order_relaxed);
    unsigned zero = std::atomic_exchange_explicit(&dark, 0, std::memory_order_relaxed);
    int sampled = std::atomic_load_explicit(&have_sample, std::memory_order_relaxed);
    LightAuditSample copy = sample;
    std::atomic_store_explicit(&have_sample, 0, std::memory_order_relaxed);
    if (!count) {
        return;
    }
    char line[LINE_CAPACITY];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS light-audit");
    field(line, &length, " reads=", static_cast<int>(count));
    field(line, &length, " dark=", static_cast<int>(zero));
    if (sampled) {
        field(line, &length, " x=", copy.x);
        field(line, &length, " y=", copy.y);
        field(line, &length, " z=", copy.z);
        field(line, &length, " height=", copy.height);
        field(line, &length, " sky=", static_cast<int>(copy.sky));
        field(line, &length, " state=", copy.state);
        field(line, &length, " section=", copy.has_section);
        field(line, &length, " light-array=", copy.has_light);
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}
