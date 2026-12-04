#include "../../../diagnostics/timing.h"
#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_json_inputs.h"
#include "pack_binary_json.h"
#include "../pack_work.h"
#include "../../state.h"
#include "../../world_transfer/world_transfer_fs.h"
#include "../../../diagnostics/network_debug.h"

enum { JSON_INPUT_BYTES = 2 * 1024 * 1024 };

struct JsonInput {
    const char *path;
    u8 *bytes;
    u32 length, used;
};
struct JsonInputs {
    JsonInput input[2];
    u32 count;
};

static int convert(void *context) {
    JsonInput *input = static_cast<JsonInput *>(context);
    NativeJsonValue root;
    char output[WT_FS_MAX_PATH];
    u32 length = text_len(input->path);
    if (length < 5 || length + 2 > sizeof(output) || input->used != input->length ||
        !pack_json_parse(input->bytes, input->length, &root)) {
        return -1;
    }
    cp(output, input->path, length - 5);
    cp(output + length - 5, ".bjson", 7);
    int valid = pack_binary_json_write(output, &root);
    pack_json_release(&root);
    return valid ? 1 : -1;
}
static void release(JsonInputs *reader) {
    for (u32 i = 0; i < 2; i++) {
        if (reader->input[i].bytes) {
            s->host.heap_free(reader->input[i].bytes);
        }
        zero(&reader->input[i], sizeof(reader->input[i]));
    }
    reader->count = 0;
}
static int flush(JsonInputs *reader) {
    int valid = !reader->count ||
                pack_work_pair(convert, &reader->input[0], reader->count == 2 ? &reader->input[1] : nullptr) > 0;
    release(reader);
    return valid;
}
static int begin(void *context, const NativeInput *input) {
    JsonInputs *reader = static_cast<JsonInputs *>(context);
    if (!input->bytes || input->bytes > JSON_INPUT_BYTES || reader->count >= 2) {
        return 0;
    }
    JsonInput *current = &reader->input[reader->count];
    current->path = input->path;
    current->length = input->bytes;
    current->bytes = static_cast<u8 *>(s->host.heap_alloc(input->bytes));
    return current->bytes != nullptr;
}
static int data(void *context, const NativeInput *, const void *bytes, u32 count) {
    JsonInputs *reader = static_cast<JsonInputs *>(context);
    JsonInput *current = &reader->input[reader->count];
    if (count > current->length - current->used) {
        return 0;
    }
    cp(current->bytes + current->used, bytes, count);
    current->used += count;
    return 1;
}
static int end(void *context, const NativeInput *) {
    JsonInputs *reader = static_cast<JsonInputs *>(context);
    return ++reader->count < 2 || flush(reader);
}

int pack_json_inputs_convert(const NativeInput *inputs) {
    NativeInput *head = nullptr;
    NativeInput **tail = &head;
    JsonInputs reader = {};
    int valid = 0;
    u32 count = 0;
    u32 started = diagnostic_clock_milliseconds();
    {
        for (const NativeInput *input = inputs; input; input = input->next) {
            if (input->texture) {
                continue;
            }
            u32 length = text_len(input->path);
            NativeInput *copy = static_cast<NativeInput *>(s->host.heap_alloc(sizeof(*copy) + length + 1));
            if (!copy) {
                goto cleanup;
            }
            copy->next = nullptr;
            copy->bytes = input->bytes;
            copy->texture = 0;
            cp(copy->path, input->path, length + 1);
            *tail = copy;
            tail = &copy->next;
            count++;
        }
        const PackInputVisitor visitor = {
            .begin = begin, .data = data, .end = end, .checksum_flags = {}, .checksums = {}, .resolve = {}};
        valid = pack_input_read(head, &visitor, &reader) && flush(&reader);
    }
cleanup:
    release(&reader);
    while (head) {
        NativeInput *next = head->next;
        s->host.heap_free(head);
        head = next;
    }
    DIAGNOSTIC_IF_ENABLED(
        NET_LOG_INFO, diagnostic_pack_json_inputs_native_json_timing(count, diagnostic_clock_milliseconds() - started));
    return valid;
}
