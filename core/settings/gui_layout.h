#ifndef NUMC3DS_GUI_LAYOUT_H
#define NUMC3DS_GUI_LAYOUT_H

/* GUI Layout in use: the server's choice for this session, else VIDEO_GUI_LAYOUT. Server messages are TextPackets
   "§NuMC3DS:<session key>:key=value;..." with the key sent in the login (NuMC3DSSessionKey).
   gui = numc3ds | classic | player */

enum { GUI_LAYOUT_NO_OVERRIDE = -1 };

int gui_layout_effective();
/* VIDEO_GUI_NUMC3DS / VIDEO_GUI_CLASSIC, or GUI_LAYOUT_NO_OVERRIDE */
int gui_layout_server_override();
void gui_layout_server_reset();
/* clears the override and makes a new session key; 0 when no random bytes were available */
int gui_layout_new_session();
/* the login's session key as 32 hex digits, or "" */
const char *gui_layout_session_key();
/* 1 when the message was a server message with this session's key (hide it from chat) */
int gui_layout_server_message(const char *message);

#endif
