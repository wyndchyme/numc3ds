#ifndef NUMC3DS_UI_TEXT_WRAP_H
#define NUMC3DS_UI_TEXT_WRAP_H

using UiTextMeasureFn = int (*)(void *context, const char *text, unsigned start, unsigned end);
unsigned ui_wrap_text(UiTextMeasureFn measure, void *context, const char *source, unsigned start, int max_width,
                      char *line, unsigned capacity, unsigned *next, int preserve_spaces);
unsigned ui_wrap_formatted_text(UiTextMeasureFn measure, void *context, const char *source, unsigned start,
                                int max_width, char *line, unsigned capacity, unsigned *next);
#endif
