#ifndef NUMC3DS_INVITE_CODE_H
#define NUMC3DS_INVITE_CODE_H

#include <3ds/types.h>

enum { INVITE_CODE_LENGTH = 9, INVITE_CODE_BYTES = 10 };

enum InviteCodeKind { INVITE_CODE_NOT_CODE, INVITE_CODE_VALID, INVITE_CODE_INVALID };

/* eight digits, with an optional middle dash, identify invites */
InviteCodeKind invite_code_parse(const char *text, char output[INVITE_CODE_BYTES]);

#endif
