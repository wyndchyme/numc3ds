#ifndef NUMC3DS_UI_FORM_CARD_H
#define NUMC3DS_UI_FORM_CARD_H
#include "ui_form_internal.h"
int ui_form_card_measure(UiForm *form, UiFormField *field);
int ui_form_card_create(UiForm *form, UiFormField *field);
void ui_form_card_draw(UiForm *form, UiFormField *field, int x, int y);
int ui_form_checkbox_measure(UiForm *form, UiFormField *field);
int ui_form_checkbox_create(UiForm *form, UiFormField *field);
void ui_form_checkbox_draw(UiForm *form, UiFormField *field, int x, int y);
#endif
