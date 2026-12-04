#include "world/world_views.h"
#include "game_views.h"
#include "../../seams.h"
#include "sign_edit_session.h"

enum {
    SIGN_MESSAGE_OFFSET = 0x60,
};

void sign_edit_session_init(SignEditSession *session, void *game, const u32 *position, void *sign) {
    session->game = game;
    session->sign = sign;
    cp(session->position, position, sizeof(session->position));
}

int sign_edit_session_valid(const SignEditSession *session) {
    if (!session->game || !session->sign) {
        return 0;
    }
    void *player = reinterpret_cast<GetPlayer>(SEAM_Player_getPlayer)(session->game);
    void *source = player ? static_cast<EntityView *>(player)->region : nullptr;
    void *sign = source ? reinterpret_cast<void *(*)(void *, const void *)>(SEAM_BlockSource_getBlockEntity)(
                              source, session->position)
                        : nullptr;
    return sign == session->sign && static_cast<BlockEntityView *>(sign)->type == 4;
}

const char *sign_edit_session_line(const SignEditSession *session, unsigned line) {
    if (line >= SIGN_LINE_COUNT || !sign_edit_session_valid(session)) {
        return "";
    }
    return *reinterpret_cast<const char **>(static_cast<u8 *>(session->sign) + SIGN_MESSAGE_OFFSET +
                                            line * sizeof(u32));
}

void sign_edit_session_set_line(const SignEditSession *session, unsigned line, const char *text) {
    if (line >= SIGN_LINE_COUNT || !sign_edit_session_valid(session)) {
        return;
    }
    u32 value;
    make_str(&value, text);
    reinterpret_cast<void (*)(void *, const u32 *, unsigned)>(SEAM_SignBlockEntity_setMessage)(session->sign, &value,
                                                                                               line);
    drop_str(&value);
}
