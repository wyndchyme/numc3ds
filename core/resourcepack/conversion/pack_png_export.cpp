#include "pack_png_export.h"
#include "pack_texture.h"
#include "pack_input_file.h"
#include "../download/pack_crc32.h"
#include "../../util/texture_3dst_format.h"
#include "../../state.h"

enum {
    PNG_BUFFER_BYTES = 16384,
    PNG_SOURCE_CACHE_BYTES = 8192,
    PNG_STRIPE_BYTES = 32768,
    ZLIB_FINISH = 4,
    ZLIB_STREAM_END = 1
};

struct PngZlibStream {
    const u8 *input;
    u32 available_input, total_input;
    u8 *output;
    u32 available_output, total_output;
    const char *message;
    void *state;
    void *(*allocate)(void *, u32, u32);
    void (*release)(void *, void *);
    void *context;
    int data_type;
    u32 adler, reserved;
};

static_assert(sizeof(PngZlibStream) == 0x38, "Native zlib stream size");
static_assert(offsetof(PngZlibStream, state) == 0x1C, "Native zlib state");

struct PngOutput {
    const PackExportStream *stream;
    u32 offset;
    u8 output[PNG_BUFFER_BYTES];
};

static void big_word(u8 *out, u32 value) {
    out[0] = value >> 24;
    out[1] = value >> 16;
    out[2] = value >> 8;
    out[3] = value;
}

static int write_bytes(PngOutput *out, const void *bytes, u32 count) {
    if (count > 0x7FFFFFFFu - out->offset ||
        (count && out->stream && !out->stream->write(out->stream->context, bytes, count))) {
        return 0;
    }
    out->offset += count;
    return 1;
}

static int chunk(PngOutput *out, const char type[4], const void *bytes, u32 count) {
    u8 header[8], checksum[4];
    big_word(header, count);
    cp(header + 4, type, 4);
    u32 crc = pack_crc32_update(~0u, header + 4, 4);
    crc = pack_crc32_update(crc, static_cast<const u8 *>(bytes), count);
    big_word(checksum, ~crc);
    return write_bytes(out, header, sizeof(header)) && write_bytes(out, bytes, count) &&
           write_bytes(out, checksum, sizeof(checksum));
}

static void *allocate_zlib(void *, u32 count, u32 size) {
    return count && size && count <= 0x7FFFFFFFu / size ? s->host.heap_alloc(count * size) : nullptr;
}

static void release_zlib(void *, void *allocation) {
    if (allocation) {
        s->host.heap_free(allocation);
    }
}

static int compress_bytes(PngZlibStream *stream, PngOutput *out, const u8 *bytes, u32 count, int finish) {
    stream->input = bytes;
    stream->available_input = count;
    int result;
    do {
        stream->output = out->output;
        stream->available_output = PNG_BUFFER_BYTES;
        result = reinterpret_cast<int (*)(void *, int)>(SEAM_nncxZlib_deflate)(stream, finish ? ZLIB_FINISH : 0);
        if (result != 0 && result != ZLIB_STREAM_END) {
            return 0;
        }
        u32 written = PNG_BUFFER_BYTES - stream->available_output;
        if (written && !chunk(out, "IDAT", out->output, written)) {
            return 0;
        }
    } while (stream->available_input || !stream->available_output || (finish && result != ZLIB_STREAM_END));
    return !finish || result == ZLIB_STREAM_END;
}

static int encode(PackInputFile *file, const Texture3dstHeader *header, u8 *stripe, u32 stripe_rows, u32 pixel_bytes,
                  const PackTexture *cached, PngOutput *out) {
    static const u8 signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
    u8 image[13] = {}, zero_filter = 0;
    big_word(image, header->width);
    big_word(image + 4, header->height);
    image[8] = 8;
    image[9] = 6;
    if (!write_bytes(out, signature, sizeof(signature)) || !chunk(out, "IHDR", image, sizeof(image))) {
        return 0;
    }
    PngZlibStream stream = {.input = {},
                            .available_input = {},
                            .total_input = {},
                            .output = {},
                            .available_output = {},
                            .total_output = {},
                            .message = {},
                            .state = {},
                            .allocate = allocate_zlib,
                            .release = release_zlib,
                            .context = {},
                            .data_type = {},
                            .adler = {},
                            .reserved = {}};
    if (reinterpret_cast<int (*)(void *, int, const char *, int)>(SEAM_nncxZlib_deflateInit)(&stream, 3, "1.2.8",
                                                                                             sizeof(stream)) != 0) {
        return 0;
    }
    int success = 1;
    u32 band_bytes = header->storage_width * stripe_rows * pixel_bytes;
    Texture3dstHeader band = *header;
    band.storage_height = band.height = stripe_rows;
    band.mip_count = 1;
    if (!cached) {
        cp(stripe, &band, sizeof(band));
    }
    for (u32 y = 0; success && y < header->height; y += stripe_rows) {
        u32 offset = sizeof(*header) + (header->storage_height - y - stripe_rows) * header->storage_width * pixel_bytes;
        u32 read;
        PackTexture texture = {};
        const PackTexture *pixels = cached;
        u32 first_row = y;
        if (!pixels) {
            success = pack_input_file_read(file, offset, stripe + sizeof(band), band_bytes, &read) &&
                      read == band_bytes && pack_texture_decode_3dst(stripe, sizeof(band) + band_bytes, &texture);
            pixels = &texture;
            first_row = 0;
        }
        for (u32 row = 0; success && row < stripe_rows && y + row < header->height; row++) {
            success = compress_bytes(&stream, out, &zero_filter, 1, 0) &&
                      compress_bytes(&stream, out, pixels->pixels + (first_row + row) * header->width * 4,
                                     header->width * 4, 0);
        }
        pack_texture_release(&texture);
    }
    success = success && compress_bytes(&stream, out, nullptr, 0, 1) && chunk(out, "IEND", nullptr, 0);
    int ended = reinterpret_cast<int (*)(void *)>(SEAM_nncxZlib_deflateEnd)(&stream);
    return success && ended == 0;
}

int pack_png_export(const char *source, const PackExportStream *stream, u32 *exported_size) {
    PackInputFile input = {};
    u8 raw[sizeof(Texture3dstHeader)];
    u32 read, size;
    u8 *stripe = nullptr, *encoded = nullptr;
    PngOutput *out = nullptr;
    PackTexture cached = {};
    int success = 0;
    *exported_size = 0;
    {
        if (!pack_input_file_open(source, &input) || !pack_input_file_size(&input, &size) || size < sizeof(raw)) {
            goto complete;
        }
        if (size <= PNG_SOURCE_CACHE_BYTES) {
            encoded = static_cast<u8 *>(s->host.heap_alloc(size));
            if (!encoded || !pack_input_file_read(&input, 0, encoded, size, &read) || read != size) {
                goto complete;
            }
            cp(raw, encoded, sizeof(raw));
        } else if (!pack_input_file_read(&input, 0, raw, sizeof(raw), &read) || read != sizeof(raw)) {
            goto complete;
        }
        Texture3dstHeader header = texture_3dst_read_header(raw);
        if (header.magic != TEXTURE_3DST_MAGIC || header.version != TEXTURE_3DST_VERSION ||
            (header.format & 255u) > TEXTURE_3DST_RGBA4 || header.storage_width < 4 || header.storage_height < 4 ||
            header.storage_width > PACK_TEXTURE_DIMENSION_LIMIT ||
            header.storage_height > PACK_TEXTURE_DIMENSION_LIMIT ||
            (header.storage_width & (header.storage_width - 1)) ||
            (header.storage_height & (header.storage_height - 1)) || !header.width || !header.height ||
            header.width > header.storage_width || header.height > header.storage_height) {
            goto complete;
        }
        u32 format = header.format & 255u;
        u32 pixel_bytes = format == TEXTURE_3DST_RGBA8 ? 4 : (format == TEXTURE_3DST_RGB8 ? 3 : 2);
        if (size < sizeof(header) + header.storage_width * header.storage_height * pixel_bytes) {
            goto complete;
        }
        u32 rows = header.storage_height < 8 ? header.storage_height : 8;
        if (encoded) {
            if (!pack_texture_decode_3dst(encoded, size, &cached)) {
                goto complete;
            }
            s->host.heap_free(encoded);
            encoded = nullptr;
            pack_input_file_close(&input);
        } else {
            while (rows * 2 <= header.storage_height &&
                   header.storage_width * rows * 2 * pixel_bytes <= PNG_STRIPE_BYTES) {
                rows *= 2;
            }
            stripe = static_cast<u8 *>(s->host.heap_alloc(sizeof(header) + header.storage_width * rows * pixel_bytes));
            if (!stripe) {
                goto complete;
            }
        }
        out = static_cast<PngOutput *>(s->host.heap_alloc(sizeof(*out)));
        if (!out) {
            goto complete;
        }
        zero(out, sizeof(*out));
        out->stream = stream;
        const PackTexture *pixels = cached.pixels ? &cached : nullptr;
        success = encode(&input, &header, stripe, rows, pixel_bytes, pixels, out);
        if (success) {
            *exported_size = out->offset;
        }
    }
complete:
    pack_input_file_close(&input);
    if (encoded) {
        s->host.heap_free(encoded);
    }
    pack_texture_release(&cached);
    if (stripe) {
        s->host.heap_free(stripe);
    }
    if (out) {
        s->host.heap_free(out);
    }
    return success;
}
