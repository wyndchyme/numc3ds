#include "pack_json.h"
#include "../../util/native_json.h"
#include "../../seams.h"

struct JsonMergeContext {
    void *destination;
    u32 depth;
};

static int merge_value(void *destination, void *defaults, u32 depth);

static int merge_member(void *context, const char *name, void *defaults) {
    JsonMergeContext *merge = static_cast<JsonMergeContext *>(context);
    void *destination = native_json_value_insert_cstring(merge->destination, name);
    return merge_value(destination, defaults, merge->depth + 1u);
}

static int merge_value(void *destination, void *defaults, u32 depth) {
    if (depth > 64) {
        return 0;
    }
    if (native_json_is_object(destination) && native_json_is_object(defaults)) {
        JsonMergeContext context = {destination, depth};
        return pack_json_visit(defaults, merge_member, &context);
    }
    if (!native_json_value_is_null(destination) && !native_json_value_is_null(defaults) &&
        native_json_value_is_array_or_null(destination) && native_json_value_is_array_or_null(defaults)) {
        u32 first_missing = pack_json_size(destination);
        u32 fallback_count = pack_json_size(defaults);
        for (u32 index = first_missing; index < fallback_count; index++) {
            native_json_value_append(destination, pack_json_index(defaults, index));
        }
        return 1;
    }
    if (native_json_value_is_null(destination)) {
        native_json_value_assign(destination, defaults);
    }
    return 1;
}

int pack_json_merge_defaults(void *destination, void *defaults) {
    if (!destination || !defaults || destination == defaults) {
        return 0;
    }
    return merge_value(destination, defaults, 0);
}
