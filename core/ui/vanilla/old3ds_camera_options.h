#ifndef NUMC3DS_OLD3DS_CAMERA_OPTIONS_H
#define NUMC3DS_OLD3DS_CAMERA_OPTIONS_H

#include "ui_controls.h"

enum { OLD3DS_CAMERA_OPTION_CAPACITY = 7 };

/* rows added to the Controls page, zero on New 3DS, which has its own right stick */
unsigned old3ds_camera_options_count();

/* fills old3ds_camera_options_count() specs, dimensions come from the stock category buttons */
void old3ds_camera_options_describe(UiControlSpec *specs, int width, int height);

/* appends the rows for built controls to the options screen's input rows, returns zero on failure */
int old3ds_camera_options_append(UiControlSet *controls, UiSharedVector *input);

/* Pushes current settings into the built controls */
void old3ds_camera_options_refresh(UiControlSet *controls);

#endif
