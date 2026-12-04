#ifndef NUMC3DS_BINDING_CAPTURE_H
#define NUMC3DS_BINDING_CAPTURE_H
using BindingCaptured = void (*)(void *context);
void binding_capture_begin(void *client_input, void *options, const char *action, BindingCaptured completed,
                           void *context);
void binding_capture_end();
int binding_capture_active();
int binding_capture_install();
#endif
