#ifndef NUMC3DS_COMMAND_FEEDBACK_H
#define NUMC3DS_COMMAND_FEEDBACK_H

enum { COMMAND_OUTPUT_CAPACITY = 8192 };

using CommandFeedbackSink = void (*)(void *context, const char *message);

struct CommandFeedbackScope {
    CommandFeedbackScope *previous;
    CommandFeedbackSink sink;
    void *context;
    unsigned count;
};

void command_feedback_begin(CommandFeedbackScope *scope, CommandFeedbackSink sink, void *context);
void command_feedback_end(CommandFeedbackScope *scope);
void command_feedback_emit(const char *message);
void command_feedback_record(const char *message);
int command_feedback_enabled(void *level);

#endif
