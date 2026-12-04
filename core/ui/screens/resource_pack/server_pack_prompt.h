#ifndef NUMC3DS_SERVER_PACK_PROMPT_H
#define NUMC3DS_SERVER_PACK_PROMPT_H

struct ServerPackPrompt;
enum ServerPackChoice { SERVER_PACK_CANCEL, SERVER_PACK_SKIP, SERVER_PACK_DOWNLOAD };
using ServerPackPromptComplete = void (*)(void *context, ServerPackChoice choice);

ServerPackPrompt *server_pack_prompt_open(void *owner, int required, ServerPackPromptComplete complete, void *context);
/* Suppresses completion when the connection is already closed */
void server_pack_prompt_cancel(ServerPackPrompt *prompt);

#endif
