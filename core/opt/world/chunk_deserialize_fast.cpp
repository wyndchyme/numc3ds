#include "../../seams.h"
#include "chunk_deserialize_fast.h"
#include "../../state.h"

constinit static NuMC3DS_Hook chunk_hook{};

using InputGetByteFn = s32 (*)(u8 *stream);
using InputReadFn = void (*)(u8 *stream, void *destination, u32 size);

static InputReadFn input_read(u8 *stream) {
    return reinterpret_cast<InputReadFn>((*reinterpret_cast<u32 **>(stream))[0x28u / 4u]);
}

static s32 numc3ds_stream_get_byte_fast(u8 *stream) {
    signed char value = 0;
    input_read(stream)(stream, &value, 1u);
    return static_cast<s32>(value);
}

int chunk_deserialize_fast_install_hooks() {
    chunk_hook.target = SEAM_LevelChunk_deserializeBlockIds;
    chunk_hook.replacement = reinterpret_cast<u32>(numc3ds_stream_get_byte_fast);
    chunk_hook.expected[0] = 0xE92D4008u;
    chunk_hook.expected[1] = 0xE3A01000u;

    if (s->host.install_hook(&chunk_hook)) {
        return -81;
    }
    return 0;
}
