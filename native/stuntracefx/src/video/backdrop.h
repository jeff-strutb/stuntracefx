/*
 * backdrop.h: the one-player race's sky and hills as the game's own 2D
 * (backdrop.c).
 */
#ifndef STUNTRACEFX_BACKDROP_H
#define STUNTRACEFX_BACKDROP_H

#include "nshvc/nshvc.h"

/* this picture's sky and hills, in a draw list of the screen's size, to show behind the 3D */
nshvc_draw_list backdrop_draw(void);
/* the panorama's picture made again at the next draw (a new course) */
void backdrop_forget(void);

#endif
