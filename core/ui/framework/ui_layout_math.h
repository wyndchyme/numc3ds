#ifndef NUMC3DS_UI_LAYOUT_MATH_H
#define NUMC3DS_UI_LAYOUT_MATH_H

struct UiRect {
    int x;
    int y;
    int width;
    int height;
};

int ui_parse_integer(const char *text, int *value);
unsigned ui_copy_utf8(char *destination, unsigned capacity, const char *source);
unsigned ui_text_next_token(const char *text, unsigned offset);
int ui_scroll_clamp(int offset, int content_height, int viewport_height);
int ui_scroll_reveal(int offset, int top, int height, int viewport_height);
UiRect ui_layout_column(UiRect row, unsigned column, unsigned columns, int spacing);
int ui_rect_contains(UiRect rectangle, int x, int y);

#endif
