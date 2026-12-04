#ifndef NUMC3DS_COMMAND_LOCALIZATION_H
#define NUMC3DS_COMMAND_LOCALIZATION_H

int command_localize(char *out, unsigned capacity, const char *key, const char *const *arguments,
                     unsigned argument_count);

#endif
