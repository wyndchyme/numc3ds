#ifndef NUMC3DS_UI_TEXT_FORMAT_H
#define NUMC3DS_UI_TEXT_FORMAT_H

/* Convert Bedrock section-sign formatting to the stock 3DS font control byte */
char ui_text_format_normalize_code(unsigned char c);
void ui_text_format_copy(char *destination, unsigned capacity, const char *source);
unsigned ui_text_format_prefix(char *destination, unsigned capacity, const char *source, unsigned end);

#endif
