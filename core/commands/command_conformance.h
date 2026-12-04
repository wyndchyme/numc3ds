#ifndef NUMC3DS_COMMAND_CONFORMANCE_H
#define NUMC3DS_COMMAND_CONFORMANCE_H

void command_conformance_capture_begin();
void command_conformance_capture_end();
void command_conformance_capture_result(const char *message);
unsigned command_conformance_capture_count();
const char *command_conformance_capture_message(unsigned index);

#endif
