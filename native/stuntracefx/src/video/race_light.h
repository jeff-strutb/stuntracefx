/*
 * race_light.h: the race's lighting, opening and closing in the whole
 * window, one player's and two players', as the game's own drawing (race_light.c).
 */
#ifndef STUNTRACEFX_RACE_LIGHT_H
#define STUNTRACEFX_RACE_LIGHT_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "video/video.h"

/* The race's lists for a picture, as the lighting leaves them: the 3D, what goes over the drops on it (fx_draw_over; id 0
   none), and the sky and hills behind it. Lit, each is
   drawn into an image and laid back through light.shade; with the view shut, the 3D is none and the sky's place is
   the colour shown instead. The opening and closing bands' rows go into the HUD's list, over everything. */
void race_light_lists(nshvc_draw_list hud, nshvc_draw_list *scene, nshvc_draw_list *over, nshvc_draw_list *back);

/* Two players: a player's view shut (its rectangle covered) or the opening's and closing's bands, into the HUD's list
   before the HUD, over the 3D and under the HUD; and the 3D's list as the lighting leaves it, each lit player's
   rectangle laid back through light.shade. */
void race_light_two_cover(nshvc_draw_list list);
void race_light_two_scene(nshvc_draw_list *scene, nshvc_draw_list *over);

/* the picture's own pixels, for an image laid back a texel to a pixel */
void race_picture_size(const ScreenShape *sh, uint32_t *w, uint32_t *h);

/* the fixed colour by line, from `start` and the level table's bands (each a line count and the channels it sets) */
void race_fixed_lines(uint16_t start, int32_t v[224]);

/* the window bands' edges, a line's for each of the original's 224 */
void race_window_lines(int32_t l1[224], int32_t r1[224], int32_t l2[224], int32_t r2[224]);

/* whether the window bands open window `which` (0 or 1) on any line */
int race_window_open(int which);

#endif
