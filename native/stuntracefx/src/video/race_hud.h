/*
 * race_hud.h: the one-player race's HUD pieces as the game's own 2D
 * (race_hud.c).
 */
#ifndef STUNTRACEFX_RACE_HUD_H
#define STUNTRACEFX_RACE_HUD_H

#include <stdint.h>

#include "nshvc/nshvc.h"

/* the pieces as placed for the window (sprites_place_full), in a draw list of the screen's size, to show over the 3D */
nshvc_draw_list race_hud_draw(const nshvc_sprite *pieces, uint32_t count);

#endif
