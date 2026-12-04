#include "../../../diagnostics/resourcepack/conversion_trace.h"
#include "pack_image.h"
#include "pack_input_file.h"
#include "../pack_work.h"
#include "../../state.h"
#include "../../../diagnostics/network_debug.h"
#include <cstddef>
#include <cstdlib>

enum { IMAGE_ALLOCATION_LIMIT = 16 * 1024 * 1024 };
constinit static const char *image_errors[3]{};
static const char **image_error_slot() {
    return &image_errors[pack_work_thread_index()];
}

static void *image_allocate(size_t length) {
    return s && length && length <= IMAGE_ALLOCATION_LIMIT ? s->host.heap_alloc(static_cast<u32>(length)) : nullptr;
}
static void image_free(void *memory) {
    if (memory) {
        s->host.heap_free(memory);
    }
}
static void *image_reallocate_sized(void *memory, size_t old_length, size_t length) {
    if (!length) {
        image_free(memory);
        return nullptr;
    }
    void *replacement = image_allocate(length);
    if (replacement && memory) {
        cp(replacement, memory, old_length < length ? old_length : length);
        image_free(memory);
    }
    return replacement;
}

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_THREAD_LOCALS
#define STBI_FAILURE_REASON_SLOT image_error_slot
#define STBI_NO_SIMD
#define STBI_MAX_DIMENSIONS PACK_IMAGE_DIMENSION_LIMIT
#define STBI_ASSERT(expression) ((void)0)
#define STBI_MALLOC(length) image_allocate(length)
#define STBI_REALLOC_SIZED(memory, old_length, length) image_reallocate_sized(memory, old_length, length)
#define STBI_FREE(memory) image_free(memory)
/* There's no libc here, so use the compiler builtin */
#define abs(value) __builtin_abs(value)
/* stb is vendored, so the project warning flags stop at its boundary, Unused stb functions are reported at the end of
   this file, after any push/pop scope, so that warning stays off for the whole file */
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#include "../vendor/stb/stb_image.h"
#pragma GCC diagnostic pop
#undef abs

namespace {
struct ImageHeaderInput {
    PackInputFile file{};
    u32 offset{};
    u32 bytes{};
    bool failed{};
};

int image_header_read(void *context, char *bytes, int count) {
    auto &input = *static_cast<ImageHeaderInput *>(context);
    if (input.failed || count <= 0) {
        return 0;
    }
    u32 requested = static_cast<u32>(count);
    if (requested > input.bytes - input.offset) {
        requested = input.bytes - input.offset;
    }
    u32 read = 0;
    if (!requested) {
        return 0;
    }
    if (!pack_input_file_read(&input.file, input.offset, bytes, requested, &read) || read > requested) {
        input.failed = true;
        return 0;
    }
    input.offset += read;
    return static_cast<int>(read);
}

void image_header_skip(void *context, int count) {
    auto &input = *static_cast<ImageHeaderInput *>(context);
    s64 next = static_cast<s64>(input.offset) + count;
    if (next < 0 || next > input.bytes) {
        input.failed = true;
        return;
    }
    input.offset = static_cast<u32>(next);
}

int image_header_eof(void *context) {
    const auto &input = *static_cast<const ImageHeaderInput *>(context);
    return input.failed || input.offset == input.bytes;
}

int image_dimensions_valid(int decoded_width, int decoded_height) {
    /* bound decoded memory separately from the GPU's upload dimensions */
    if (decoded_width <= 0 || decoded_height <= 0 || decoded_width > STBI_MAX_DIMENSIONS ||
        decoded_height > STBI_MAX_DIMENSIONS ||
        static_cast<u64>(decoded_width) * static_cast<u64>(decoded_height) > PACK_IMAGE_PIXEL_LIMIT) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_image_image_size_failed(static_cast<u32>(decoded_width),
                                                                                    static_cast<u32>(decoded_height),
                                                                                    PACK_IMAGE_PIXEL_LIMIT));
        return 0;
    }
    return 1;
}
}  // namespace

int pack_image_file_dimensions(const char *path, u32 *width, u32 *height) {
    if (!path || !width || !height) {
        return 0;
    }
    *width = 0;
    *height = 0;
    ImageHeaderInput input;
    if (!pack_input_file_open(path, &input.file)) {
        return 0;
    }
    int decoded_width = 0;
    int decoded_height = 0;
    int components = 0;
    const stbi_io_callbacks callbacks{image_header_read, image_header_skip, image_header_eof};
    int ok = pack_input_file_size(&input.file, &input.bytes) && input.bytes && input.bytes <= 0x7FFFFFFFu &&
             stbi_info_from_callbacks(&callbacks, &input, &decoded_width, &decoded_height, &components);
    pack_input_file_close(&input.file);
    if (!ok || input.failed || !image_dimensions_valid(decoded_width, decoded_height)) {
        return 0;
    }
    *width = static_cast<u32>(decoded_width);
    *height = static_cast<u32>(decoded_height);
    return 1;
}

int pack_image_decode(const u8 *source, u32 length, u8 **pixels, u32 *width, u32 *height) {
    int decoded_width = 0;
    int decoded_height = 0;
    int components = 0;
    if (!source || !length || length > 0x7FFFFFFFu || !pixels || !width || !height) {
        return 0;
    }
    *pixels = nullptr;
    *width = 0;
    *height = 0;
    if (!stbi_info_from_memory(source, static_cast<int>(length), &decoded_width, &decoded_height, &components)) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_image_image_header_failed(stbi_failure_reason()));
        return 0;
    }
    if (!image_dimensions_valid(decoded_width, decoded_height)) {
        return 0;
    }
    u8 *decoded =
        stbi_load_from_memory(source, static_cast<int>(length), &decoded_width, &decoded_height, &components, 4);
    if (!decoded) {
        DIAGNOSTIC_IF_ENABLED(NET_LOG_INFO, diagnostic_pack_image_image_decode_failed(stbi_failure_reason()));
        return 0;
    }
    *pixels = decoded;
    *width = static_cast<u32>(decoded_width);
    *height = static_cast<u32>(decoded_height);
    return 1;
}
