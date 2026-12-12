#ifndef NUMC3DS_CHEST_LAYOUT_H
#define NUMC3DS_CHEST_LAYOUT_H

/* chest on the top screen, inventory on the bottom. chest buttons live in a virtual area above the bottom screen:
   bottom x 0..320, y 0..240; top x -40..360, y -240..0 */

constexpr int CHEST_LAYOUT_TOP_OFFSET_X = 40;   /* top x = virtual x + 40 */
constexpr int CHEST_LAYOUT_TOP_OFFSET_Y = 240;  /* top y = virtual y + 240 */

/* the screen uses the two-screen layout (a chest, with the GUI Layout setting on NuMC3DS) */
int chest_layout_active(const void *screen);
/* the area the cursor and slots may use, in virtual coordinates */
void chest_layout_bounds(const void *screen, float *left, float *top, float *right, float *bottom);
/* draws whichever screens the mask names, including the cursor and carried stack; returns 0 when not active */
int chest_layout_render(void *screen, unsigned mask);
/* closes a chest screen whose block entity is gone; 1 when it did */
int chest_layout_close_if_orphaned(void *screen);
int chest_layout_install();

#endif
