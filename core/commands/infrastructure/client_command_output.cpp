#include "../client_command_output.h"
#include "../command_origin_access.h"
#include "../command_origin_vtable.h"
#include "../command_feedback.h"
#include "../entity_message_service.h"
#include "../native_output.h"
#include "../native_property_bag.h"
#include "../../ui/screens/chat/chat_ui.h"
#include "../../native_string.h"
#include "../native_types.h"
#include <array>

namespace {

struct CommandExecutionView {
    NativeGstdString request_id;
    u8 reserved04[5];
    u8 step;
    u8 reserved0A[0x46];
    void *origin;
    void *input;
    void *output;
};
static_assert(offsetof(CommandExecutionView, step) == 9);
static_assert(offsetof(CommandExecutionView, origin) == 0x50);
static_assert(offsetof(CommandExecutionView, output) == 0x58);

struct OutputSenderView {
    void **vtable;
    void *owner;
};
static_assert(sizeof(OutputSenderView) == 8);

constinit std::array<void *, 4> client_vtable{};

void format_result(NativeGstdString *out, const NativeCommandOverload &overload, void *output, bool localize) {
    auto *formatter = reinterpret_cast<void *>(overload.formatter);
    if (!formatter) {
        native_string_construct(out, "");
        return;
    }
    auto **vtable = *static_cast<void ***>(formatter);
    reinterpret_cast<void (*)(void *, void *, void *, bool)>(vtable[2])(out, formatter, output, localize);
}

void format_error(NativeGstdString *out, const NativeCommandOverload &overload, void *output) {
    u32 formatter[2];
    reinterpret_cast<void (*)(void *, const void *)>(SEAM_CommandStringErrorFormatter_ctor)(formatter, &overload);
    reinterpret_cast<void (*)(void *, void *, void *)>(SEAM_CommandStringErrorFormatter_format)(out, formatter, output);
}

void send_line(void *player, const NativeGstdString &line, bool speech) {
    const char *bytes;
    u32 length;
    if (native_string_view(&line, &bytes, &length) && length) {
        command_feedback_record(bytes);
        if (player) {
            command_entity_display_text(player, line, speech);
        } else {
            chat_ui_receive_message("", bytes);
        }
    }
}

void send(OutputSenderView *self, const NativeCommandOverload *overload, CommandExecutionView *context) {
    auto **origin_vtable = *static_cast<void ***>(context->origin);
    void *receiver =
        reinterpret_cast<void *(*)(void *)>(origin_vtable[COMMAND_ORIGIN_VTBL_OUTPUT_RECEIVER])(context->origin);
    auto **receiver_vtable = *static_cast<void ***>(receiver);
    const u32 type = reinterpret_cast<u32 (*)(void *)>(receiver_vtable[COMMAND_ORIGIN_VTBL_TYPE])(receiver);
    if (type == 4 || type == 5) {
        reinterpret_cast<void (*)(void *, const void *, void *)>(SEAM_CommandOutputSender_sendOverWebsocket)(
            self, overload, context);
        return;
    }
    if (type != 0 && type != 3) {
        if (type == 1 || type == 2 || type == 6) {
            reinterpret_cast<void (*)(void *, const void *, void *)>(SEAM_CommandOutputSender_send)(self, overload,
                                                                                                    context);
        }
        return;
    }
    void *player = nullptr;
    void *level = nullptr;
    if (type == 0) {
        level = native_command_origin_level(receiver);
        player = native_command_origin_entity(receiver);
        if (!level || !player) {
            return;
        }
    }
    int status = static_cast<int>(native_command_status_code(native_command_result_success()));
    native_bag_get_int(context->output, "statusCode", &status);
    NativeOwnedString text;
    if (status < 0) {
        format_error(text.out(), *overload, context->output);
        NativeOwnedString colored;
        reinterpret_cast<void (*)(void *, const char *, const void *)>(SEAM_gstd_string_concat)(colored.out(),
                                                                                                "\xC2\xA7"
                                                                                                "c",
                                                                                                text.get());
        send_line(player, *colored.get(), false);
        return;
    }
    if (type == 0 && !command_feedback_enabled(level)) {
        return;
    }
    if (static_cast<u32>(status) ==
        native_command_status_code(native_command_result_at(SEAM_CommandResult_requestInitiated))) {
        char step[4];
        reinterpret_cast<int (*)(char *, u32, const char *, ...)>(SEAM_gstd_snprintfBuffered)(step, sizeof(step), "%u",
                                                                                              context->step);
        NativeOwnedString key("commands.generic.async.initiated"), step_value(step);
        NativeGstdString values[] = {context->request_id, *step_value.get()};
        NativeStringVector arguments{values, values + 2, values + 2};
        reinterpret_cast<void (*)(void *, const void *, const void *)>(SEAM_Localization_get)(text.out(), key.get(),
                                                                                              &arguments);
        send_line(player, *text.get(), false);
        return;
    }
    format_result(text.out(), *overload, context->output, true);
    NativeOwnedStringVector lines;
    reinterpret_cast<void (*)(const void *, int, void *)>(SEAM_Util_splitString)(text.get(), '\n', lines.get());
    for (const auto &line : lines) {
        send_line(player, line, overload->output_to_speech != 0);
    }
}

}  // namespace

int native_client_command_output_attach(void *commands) {
    auto *sender = commands ? reinterpret_cast<OutputSenderView **>(commands)[1] : nullptr;
    if (!sender) {
        return 0;
    }
    if (sender->vtable == client_vtable.data()) {
        return 1;
    }
    if (sender->vtable != reinterpret_cast<void **>(SEAM_CommandOutputSender_vtable)) {
        return 0;
    }
    if (!client_vtable[2]) {
        cp(client_vtable.data(), sender->vtable, sizeof(client_vtable));
        client_vtable[2] = reinterpret_cast<void *>(send);
    }
    sender->vtable = client_vtable.data();
    return 1;
}
