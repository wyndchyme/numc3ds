#include "font_mesh.h"
#include "../../seams.h"

#include <cstddef>

static_assert(sizeof(FontTextPart) == 0x88, "MC3DS 1.9.19 text mesh entry");
static_assert(offsetof(FontTextPart, texture) == 0x64, "MC3DS 1.9.19 text texture entry");
static_assert(sizeof(FontText) == 0x20, "MC3DS 1.9.19 rendered text result");

static void release_storage(FontText *text) {
    if (text->begin) {
        (reinterpret_cast<void (*)(void *, unsigned, int)>(SEAM_gstd_allocator_deallocate))(
            text->begin, static_cast<unsigned>(text->capacity - text->begin), 0);
    }
    text->begin = nullptr;
    text->end = nullptr;
    text->capacity = nullptr;
}

void font_mesh_destroy(FontText *text) {
    for (FontTextPart *part = text->begin; part != text->end; part++) {
        (reinterpret_cast<void (*)(void *)>(SEAM_TexturePtrDtor))(part->texture);
        (reinterpret_cast<void (*)(void *)>(SEAM_Mesh_dtor))(part->mesh);
    }
    release_storage(text);
}

static void move_parts(FontTextPart *destination, FontText *source) {
    for (FontTextPart *part = source->begin; part != source->end; ++part, ++destination) {
        (reinterpret_cast<void *(*)(void *, void *)>(SEAM_Mesh_moveConstruct))(destination->mesh, part->mesh);
        (reinterpret_cast<void *(*)(void *, const void *)>(SEAM_TexturePtrCopyCtor))(destination->texture,
                                                                                     part->texture);
    }
}

int font_mesh_append(FontText *destination, FontText *source) {
    unsigned added = source->begin ? static_cast<unsigned>(source->end - source->begin) : 0;
    if (!added) {
        return 1;
    }
    unsigned count = destination->begin ? static_cast<unsigned>(destination->end - destination->begin) : 0;
    if (!count) {
        release_storage(destination);
        destination->begin = source->begin;
        destination->end = source->end;
        destination->capacity = source->capacity;
        source->begin = nullptr;
        source->end = nullptr;
        source->capacity = nullptr;
        return 1;
    }
    if (added > UINT32_MAX / sizeof(FontTextPart) - count) {
        return 0;
    }
    unsigned total = count + added;
    if (static_cast<unsigned>(destination->capacity - destination->begin) >= total) {
        move_parts(destination->end, source);
        destination->end += added;
    } else {
        FontTextPart *parts = static_cast<FontTextPart *>(
            (reinterpret_cast<void *(*)(unsigned)>(SEAM_operator_new))(total * sizeof(*parts)));
        if (!parts) {
            return 0;
        }
        move_parts(parts, destination);
        move_parts(parts + count, source);
        font_mesh_destroy(destination);
        destination->begin = parts;
        destination->end = parts + total;
        destination->capacity = parts + total;
    }
    font_mesh_destroy(source);
    return 1;
}
