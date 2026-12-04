#ifndef NUMC3DS_COMMAND_CHAT_SERVICE_H
#define NUMC3DS_COMMAND_CHAT_SERVICE_H

struct NativeGstdString;
int command_chat_announcement(void *game, void *level, const NativeGstdString &sender, const NativeGstdString &message);
int command_chat_whisper(void *game, void *player, const NativeGstdString &sender, const NativeGstdString &message);
int command_chat_emote(void *level, const NativeGstdString &sender, const NativeGstdString &action);

#endif
