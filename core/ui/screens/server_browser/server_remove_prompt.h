#ifndef NUMC3DS_SERVER_REMOVE_PROMPT_H
#define NUMC3DS_SERVER_REMOVE_PROMPT_H

struct ServerRemovePrompt;
using ServerRemoveComplete = void (*)(void *context, int accepted);

ServerRemovePrompt *server_remove_prompt_open(void *owner, ServerRemoveComplete complete, void *context);
/* Detaches the completion callback before cancelling the native dialog */
void server_remove_prompt_cancel(ServerRemovePrompt *prompt);

#endif
