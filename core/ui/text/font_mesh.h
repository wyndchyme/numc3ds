#ifndef NUMC3DS_FONT_MESH_H
#define NUMC3DS_FONT_MESH_H

#include <stdint.h>

struct FontTextPart {
    uint8_t mesh[0x64];
    uint8_t texture[0x20];
    uint8_t padding[4];
};

struct FontText {
    FontTextPart *begin;
    FontTextPart *end;
    FontTextPart *capacity;
    float color[4];
    uint32_t flags;
};

/* on success, moves source parts into destination, failure leaves both intact */
int font_mesh_append(FontText *destination, FontText *source);
void font_mesh_destroy(FontText *text);

#endif
