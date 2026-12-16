/*
 * race_hud.h: the one-player race's HUD as the game's own 2D
 * (race_hud.c).
 */
#ifndef STUNTRACEFX_RACE_HUD_H
#define STUNTRACEFX_RACE_HUD_H

#include <stdint.h>

#include "nshvc/nshvc.h"

/* the panel row's boxes and the readouts, placed for the window, in a draw list of the screen's size, over the 3D */
nshvc_draw_list race_hud_draw(void);
/* at the end of an update that ran a race step: the readouts as it left them, to ease the next step's pictures */
void race_hud_step_end(void);

#endif
