#ifndef NUMC3DS_SIGN_EDITOR_TEXT_H
#define NUMC3DS_SIGN_EDITOR_TEXT_H

#include "world/sign/sign_edit_session.h"

struct SignEditorText {
    char *accepted;
    char *line_buffer;
    unsigned capacity;
    unsigned cursor;
    unsigned line_cursor;
    int line;
};

int sign_editor_text_open(SignEditorText *editor, const SignEditSession *session, int line);
void sign_editor_text_close(SignEditorText *editor);
int sign_editor_text_update(SignEditorText *editor, const SignEditSession *session, void *font, const char *text,
                            unsigned cursor);

#endif
