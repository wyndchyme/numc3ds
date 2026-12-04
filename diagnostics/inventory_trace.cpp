#include "inventory_trace.h"
#include "sd_logger.h"
#include "../core/state.h"

void inventory_trace_input(InventoryTraceEvent event, unsigned elapsed, int detail, int hover,
                           const InventoryModel *model, const InventoryGestures *gestures,
                           const InventoryPointer *pointer) {
    static const char *const names[] = {"press", "coalesce", "activated", "controller", "release"};
    if (!sd_logger_enabled() || static_cast<unsigned>(event) >= sizeof(names) / sizeof(names[0])) {
        return;
    }

    char line[160] = {};
    unsigned length = 0;
    append(line, sizeof(line), &length, "inventory ");
    append(line, sizeof(line), &length, names[event]);
    const int values[] = {hover,
                          static_cast<int>(inventory_stack_count(&model->carried)),
                          gestures->stage,
                          static_cast<int>(elapsed),
                          detail,
                          static_cast<int>(pointer->x),
                          static_cast<int>(pointer->y)};
    for (unsigned i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        append(line, sizeof(line), &length, " ");
        append_int(line, sizeof(line), &length, values[i]);
    }
    append(line, sizeof(line), &length, "\n");
    s->host.debug_string(line, length);
}
