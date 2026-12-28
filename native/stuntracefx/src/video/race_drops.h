/*
 * race_drops.h: the drops of water on the windscreen, seen from inside the car (race_drops.c).
 */
#ifndef STUNTRACEFX_RACE_DROPS_H
#define STUNTRACEFX_RACE_DROPS_H

#include "nshvc/nshvc.h"

/* The race's 3D with the drops of the picture shown over it: with none, or the view shut (id 0), the lists as they are;
   else `scene` is one list of the sky and hills (`back`, then id 0; NULL when they are in the 3D's own list), the 3D and
   the drops. */
void race_drops_draw(nshvc_draw_list *scene, nshvc_draw_list *back);

#endif
