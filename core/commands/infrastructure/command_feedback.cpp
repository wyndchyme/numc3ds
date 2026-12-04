#include "../command_feedback.h"
#include "../command_conformance.h"

constinit static CommandFeedbackScope *current_scope{};

void command_feedback_begin(CommandFeedbackScope *scope, CommandFeedbackSink sink, void *context) {
    scope->previous = current_scope;
    scope->sink = sink;
    scope->context = context;
    scope->count = 0;
    current_scope = scope;
}

void command_feedback_end(CommandFeedbackScope *scope) {
    if (current_scope == scope) {
        current_scope = scope->previous;
    }
}

void command_feedback_record(const char *message) {
    if (!message || !message[0]) {
        return;
    }
    command_conformance_capture_result(message);
    if (current_scope) {
        current_scope->count++;
    }
}

void command_feedback_emit(const char *message) {
    command_feedback_record(message);
    if (message && message[0] && current_scope && current_scope->sink) {
        current_scope->sink(current_scope->context, message);
    }
}
