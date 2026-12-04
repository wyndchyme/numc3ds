#include "mesh_schedule_trace.h"
#include "sd_logger.h"
#include "../core/state.h"

enum { FREE_BUILDERS_BEGIN = 0x858, FREE_BUILDERS_END = 0x85c, OUTCOMES = 4 };

constinit static unsigned generation{}, outcomes[OUTCOMES]{}, queued_now{}, queued_peak{}, build_limit{}, free_now{};
constinit static unsigned small_batches{}, small_candidates{}, candidates_last{};

static int enabled() {
    if (!sd_logger_enabled()) {
        return 0;
    }
    unsigned current = sd_logger_generation();
    if (current != generation) {
        zero(outcomes, sizeof(outcomes));
        queued_peak = 0;
        small_batches = small_candidates = candidates_last = 0;
        generation = current;
    }
    return 1;
}

void mesh_schedule_trace_candidates(unsigned count) {
    if (!enabled()) {
        return;
    }
    candidates_last = count;
    if (count && count < 16) {
        small_batches++;
        small_candidates += count;
    }
}

void mesh_schedule_trace_admission(const void *builder, unsigned queued, unsigned limit, MeshAdmission outcome) {
    if (!enabled()) {
        return;
    }
    if (static_cast<unsigned>(outcome) >= OUTCOMES) {
        return;
    }
    outcomes[outcome]++;
    queued_now = queued;
    if (queued > queued_peak) {
        queued_peak = queued;
    }
    build_limit = limit;
    const unsigned char *bytes = static_cast<const unsigned char *>(builder);
    unsigned begin = *reinterpret_cast<const unsigned *>(bytes + FREE_BUILDERS_BEGIN);
    unsigned end = *reinterpret_cast<const unsigned *>(bytes + FREE_BUILDERS_END);
    free_now = end >= begin ? (end - begin) / sizeof(void *) : 0;
}

static void field(char *line, unsigned *length, const char *label, unsigned value) {
    append(line, 320, length, label);
    append_int(line, 320, length, static_cast<int>(value));
}

void mesh_schedule_trace_report() {
    if (!sd_logger_enabled() || generation != sd_logger_generation() ||
        !(outcomes[0] | outcomes[1] | outcomes[2] | outcomes[3] | small_batches)) {
        return;
    }
    char line[320];
    unsigned length = 0;
    append(line, sizeof(line), &length, "NuMC3DS mesh-admission");
    field(line, &length, " admitted=", outcomes[MESH_ADMITTED]);
    field(line, &length, " limit-deferrals=", outcomes[MESH_DEFERRED_LIMIT]);
    field(line, &length, " reserve-deferrals=", outcomes[MESH_DEFERRED_RESERVE]);
    field(line, &length, " native-rejected=", outcomes[MESH_NATIVE_REJECTED]);
    field(line, &length, " queued=", queued_now);
    field(line, &length, " queued-peak=", queued_peak);
    field(line, &length, " limit=", build_limit);
    field(line, &length, " builders-free=", free_now);
    field(line, &length, " small-batches=", small_batches);
    field(line, &length, " small-candidates=", small_candidates);
    field(line, &length, " candidates-last=", candidates_last);
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
    zero(outcomes, sizeof(outcomes));
    queued_peak = queued_now;
    small_batches = small_candidates = 0;
}
