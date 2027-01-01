#ifndef NUMC3DS_UI_OPTION_ROW_H
#define NUMC3DS_UI_OPTION_ROW_H

#include "ui_types.h"
/* moves the caption and the control to the right */
void ui_option_row_set_indent(void *row, int indent);
void ui_option_row_set_section(void *row, const char *key, const char *text);
using UiOptionRowFormat = void (*)(void *context, char *text, unsigned capacity);
/* the formatter context is borrowed for the lifetime of the row */
int ui_option_row_set_formatter(void *row, UiOptionRowFormat format, void *context);

/* keeps NamedOptionItem caption spacing even w/o a caption. optional horizontal ref aligns child X + width each
   layout, lay it out first and keep it alive as long as the row. caption getter resolves label_key, keep that alive too */
int ui_option_row_create_shared(const UiShared *child, const char *label_key, const char *label_text,
                                const UiElementView *horizontal_reference, UiShared *row);
/* use the option's caption and slider spacing */
int ui_option_row_create_bound_shared(const UiShared *child, const void *option, UiShared *row);

#endif
