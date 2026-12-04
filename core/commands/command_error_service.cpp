#include "game_views.h"
#include "command_error_service.h"
#include "../util/string_util.h"
#include "../util/math_util.h"
#include "../rt.h"
#include "../state.h"
#include "../seams.h"
#include "native_output.h"
#include "command_feedback.h"
#include "native_callbacks.h"
#include "command_localization.h"
#include "native_property_bag.h"

const char command_unavailable[] = "Commands are not enabled in this world.";
const char command_failed[] = "Command execution failed.";
const char command_permission[] = "You do not have permission to use this command.";
const char command_syntax[] = "Syntax error. Use /help for command syntax.";

void result_text(const char *t) {
    command_feedback_emit(t);
}

void result_number(const char *prefix, int value) {
    char out[MAX_TEXT + 1];
    unsigned n = 0;
    out[0] = 0;
    append(out, sizeof(out), &n, prefix);
    append_int(out, sizeof(out), &n, value);
    result_text(out);
}

int fail_syntax() {
    fail_command_localized("commands.generic.syntax");
    if (native_callback_is_active()) {
        const u32 result = native_command_result_error();
        native_callback_set_result(result);
        native_output_set_status(native_callback_current_output_bag(), native_command_status_code(result), nullptr);
    }
    return 0;
}

int fail_command(const char *message) {
    if (message == command_failed) {
        return fail_command_localized("commands.generic.exception");
    }
    if (message == command_unavailable) {
        return fail_command_localized("commands.generic.disabled");
    }
    if (message == command_permission) {
        return fail_command_localized("commands.generic.permission");
    }
    if (message == command_syntax) {
        return fail_command_localized("commands.generic.syntax");
    }
    char output[COMMAND_OUTPUT_CAPACITY];
    unsigned length = 0;
    if (native_callback_is_active()) {
        native_callback_set_error_result();
        native_output_set_status(native_callback_current_output_bag(),
                                 native_command_status_code(native_callback_current_result()), message);
        return 0;
    }
    output[0] = 0;
    append(output, sizeof(output), &length,
           "\xC2\xA7"
           "c");
    append(output, sizeof(output), &length, message);
    result_text(output);
    return 0;
}

int fail_command_localized(const char *key) {
    return fail_command_localized_args(key, nullptr, 0);
}

int fail_command_localized_args(const char *key, const char *const *arguments, unsigned argument_count) {
    if (native_callback_is_active()) {
        native_callback_set_error_result();
        void *output = native_callback_current_output_bag();
        native_output_set_status(output, native_command_status_code(native_callback_current_result()), key);
        if (argument_count) {
            native_bag_set_result_list(output, "errorMsgParams", arguments, argument_count);
        }
        return 0;
    }
    char text[COMMAND_OUTPUT_CAPACITY];
    if (command_localize(text, sizeof(text), key, arguments, argument_count)) {
        return fail_command(text);
    }
    return fail_command(key);
}

static int fail_number_bound(const char *key, int value, int bound) {
    char number[16], limit[16];
    unsigned length = 0;
    const char *arguments[2] = {number, limit};
    number[0] = 0;
    limit[0] = 0;
    append_int(number, sizeof(number), &length, value);
    length = 0;
    append_int(limit, sizeof(limit), &length, bound);
    return fail_command_localized_args(key, arguments, 2);
}

int fail_number_too_small(int value, int minimum) {
    return fail_number_bound("commands.generic.num.tooSmall", value, minimum);
}

int fail_number_too_big(int value, int maximum) {
    return fail_number_bound("commands.generic.num.tooBig", value, maximum);
}

int command_valid_range(int value, int minimum, int maximum) {
    if (value < minimum) {
        return fail_number_too_small(value, minimum);
    }
    if (value > maximum) {
        return fail_number_too_big(value, maximum);
    }
    return 1;
}

void item_not_found(const char *name) {
    const char *arguments[1] = {name};
    fail_command_localized_args("commands.give.item.notFound", arguments, 1);
}

int send_command_chat(void *player, const char *source_text, const char *message) {
    StrCtor ctor = reinterpret_cast<StrCtor>(SEAM_StrCtor);
    StrDtor dtor = reinterpret_cast<StrDtor>(SEAM_StrDtor);
    PacketCtor packet_ctor = reinterpret_cast<PacketCtor>(SEAM_TextPacket_ctor);
    PacketDtor packet_dtor = reinterpret_cast<PacketDtor>(SEAM_TextPacket_dtor);
    LoopbackSend loopback_send = reinterpret_cast<LoopbackSend>(SEAM_LoopbackSend);
    u32 source = 0, msg = 0, source_scratch = 0, msg_scratch = 0, vec[3], pkt[8];
    void *sender = static_cast<PlayerView *>(player)->packet_sender;
    if (!sender) {
        return 0;
    }
    zero(vec, sizeof(vec));
    zero(pkt, sizeof(pkt));
    ctor(&source, source_text, &source_scratch);
    ctor(&msg, message, &msg_scratch);
    packet_ctor(pkt, 1, &source, &msg, vec);
    loopback_send(sender, pkt);
    packet_dtor(pkt);
    dtor(&msg);
    dtor(&source);
    return 1;
}

void action_message(void *player, const char *message) {
    CopyEntityName copy_name = reinterpret_cast<CopyEntityName>(SEAM_CopyEntityName);
    StrDtor dtor = reinterpret_cast<StrDtor>(SEAM_StrDtor);
    u32 name = 0;
    char out[MAX_TEXT + 1];
    unsigned n = 0;
    copy_name(&name, player);
    char *raw = reinterpret_cast<char *>(name);
    out[0] = 0;
    append(out, sizeof(out), &n, "* ");
    append(out, sizeof(out), &n, raw && raw[0] ? raw : "Player");
    append(out, sizeof(out), &n, " ");
    append(out, sizeof(out), &n, message);
    dtor(&name);
    send_command_chat(player, "", out);
}

int fail_unknown_block(const char *name) {
    const char *arguments[1] = {name ? name : ""};
    return fail_command_localized_args("commands.give.block.notFound", arguments, 1);
}
