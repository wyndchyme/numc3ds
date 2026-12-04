#ifndef NUMC3DS_COMMAND_BLOCK_LAYOUT_H
#define NUMC3DS_COMMAND_BLOCK_LAYOUT_H
#include "ui_form_screen.h"
enum { CB_LAYOUT_COMMAND, CB_LAYOUT_NAME, CB_LAYOUT_MODE, CB_LAYOUT_CONDITION, CB_LAYOUT_REDSTONE, CB_LAYOUT_OUTPUT };
void command_block_layout_begin(UiForm *form);
void command_block_layout_field(UiForm *form, unsigned role);
#endif
