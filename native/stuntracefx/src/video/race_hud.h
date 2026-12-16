/*
 * race_hud.h: the race's HUD as the game's own 2D (race_hud.c).
 */
#ifndef STUNTRACEFX_RACE_HUD_H
#define STUNTRACEFX_RACE_HUD_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "hud/race_readouts.h"

/* the panel row's boxes and the readouts, placed for the window, in a draw list of the screen's size, over the 3D */
nshvc_draw_list race_hud_draw(void);
/* the readouts alone, placed as race_hud_draw places them (the results' page: its own boxes under its pieces) */
nshvc_draw_list race_hud_readouts_draw(void);
/* at the end of an update that ran a race step: the readouts as it left them, to ease the next step's pictures */
void race_hud_step_end(void);
/* two players: the readouts (race_two_readouts), eased between updates as the one player's are, in the original's
   places; the count */
int race_hud_two_readouts(HudGlyph *out, int max);
/* glyphs into list `into` at their places, a pixel a list pixel, in order (the later over the earlier) */
void race_hud_glyphs_draw(nshvc_draw_list into, const HudGlyph *glyphs, int n);
/* one glyph into list `into` at x, y, `s` list pixels a pixel; neighbours from one picture go in one call, so after
   the last, before anything else is drawn into the list: race_hud_glyphs_end */
void race_hud_glyph_draw(nshvc_draw_list into, const HudGlyph *o, float x, float y, float s);
void race_hud_glyphs_end(void);

#endif
