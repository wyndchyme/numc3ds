#ifndef NUMC3DS_SIGN_EDIT_SESSION_H
#define NUMC3DS_SIGN_EDIT_SESSION_H

#include "rt.h"

enum { SIGN_LINE_COUNT = 4 };
struct SignEditSession {
    void *game;
    u32 position[3];
    void *sign;
};

void sign_edit_session_init(SignEditSession *session, void *game, const u32 *position, void *sign);
int sign_edit_session_valid(const SignEditSession *session);
const char *sign_edit_session_line(const SignEditSession *session, unsigned line);
void sign_edit_session_set_line(const SignEditSession *session, unsigned line, const char *text);

#endif
