#ifndef NUMC3DS_PLAYER_SAVE_H
#define NUMC3DS_PLAYER_SAVE_H

void player_read_saved_game_mode(void *player, const void *tag) asm("player_read_saved_game_mode");
int player_save_install_hooks();

#endif
