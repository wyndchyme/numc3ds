#include "terrain_render_timing.h"
#include "sd_logger.h"
#include "../core/state.h"
#include "../core/render/terrain_mesh_clusters.h"

constinit static unsigned requested[3]{}, submitted{}, draws{};
constinit static unsigned cache_misses[3]{}, changed_words{};
constinit static unsigned sort_calls{}, sort_skips{}, sort_items{};

void terrain_render_timing_sort(unsigned count, bool ordered) {
    if (sd_logger_enabled()) {
        sort_calls++;
        sort_skips += ordered;
        sort_items += count;
    }
}

void terrain_render_timing_cache_miss(unsigned reason, unsigned changed_word) {
    if (sd_logger_enabled() && reason < 3) {
        cache_misses[reason]++;
        if (reason == TERRAIN_CACHE_IDENTITY_CHANGED && changed_word < 32) {
            changed_words |= 1u << changed_word;
        }
    }
}

void terrain_render_timing_pass(unsigned indices, unsigned mode) {
    if (sd_logger_enabled() && mode < 3) {
        requested[mode] += indices;
    }
}

void terrain_render_timing_draw(unsigned indices) {
    if (sd_logger_enabled() && indices) {
        submitted += indices;
        draws++;
    }
}

void terrain_render_timing_report(unsigned frames) {
    if (!sd_logger_enabled()) {
        return;
    }
    char line[512];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS terrain-cost");
    unsigned cluster_bytes, fine_bytes;
    terrain_mesh_clusters_usage(&cluster_bytes, &fine_bytes);
    const unsigned values[] = {frames,          requested[0],  requested[1],    requested[2],
                               submitted,       draws,         cache_misses[0], cache_misses[1],
                               cache_misses[2], changed_words, cluster_bytes,   fine_bytes,
                               sort_calls,      sort_skips,    sort_items};
    static const char *const names[] = {
        " frames=",        " native-indices=", " coarse-indices=",  " fine-indices=",  " submitted-indices=",
        " draws=",         " record-misses=",  " identity-misses=", " bounds-misses=", " changed-words=",
        " cluster-bytes=", " fine-bytes=", " sort-calls=", " sort-skips=", " sort-items="};
    for (unsigned i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        append(line, sizeof(line), &length, names[i]);
        append_int(line, sizeof(line), &length, static_cast<int>(values[i]));
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    requested[0] = requested[1] = requested[2] = submitted = draws = 0;
    cache_misses[0] = cache_misses[1] = cache_misses[2] = changed_words = 0;
    sort_calls = sort_skips = sort_items = 0;
}
