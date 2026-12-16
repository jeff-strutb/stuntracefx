/*
 * race_light.h: the one-player race's lighting, opening and closing in the
 * whole window, as the game's own drawing (race_light.c).
 */
#ifndef STUNTRACEFX_RACE_LIGHT_H
#define STUNTRACEFX_RACE_LIGHT_H

#include <stdint.h>

#include "nshvc/nshvc.h"

/* The race's lists for a picture, as the lighting leaves them: the 3D, and the sky and hills behind it. Lit, each is
   drawn into an image and laid back through light.shade; with the view shut, the 3D is none and the sky's place is
   the colour shown instead. The opening and closing bands' rows go into the HUD's list, over everything. */
void race_light_lists(nshvc_draw_list hud, nshvc_draw_list *scene, nshvc_draw_list *back);

/* the fixed colour by line, from `start` and the level table's bands (each a line count and the channels it sets) */
void race_fixed_lines(uint16_t start, int32_t v[224]);

/* the window bands' edges, a line's for each of the original's 224 */
void race_window_lines(int32_t l1[224], int32_t r1[224], int32_t l2[224], int32_t r2[224]);

/* whether the window bands open window `which` (0 or 1) on any line */
int race_window_open(int which);

#endif
