#ifndef NUMC3DS_FONT_FALLBACK_H
#define NUMC3DS_FONT_FALLBACK_H

int font_fallback_install();
/* changes when a font is reloaded or destroyed */
unsigned font_fallback_generation();
/* returned fonts and glyph metrics are borrowed until the font reloads or is destroyed */
void *font_fallback_font(void *font);
/* writes the font supplying the returned metrics to glyph_font, which must be non-null */
const int *font_fallback_glyph(void *font, unsigned codepoint, void **glyph_font);

#endif
