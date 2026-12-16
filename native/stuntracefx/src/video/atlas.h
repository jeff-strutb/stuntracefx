/*
 * atlas.h: the atlas the pieces and the HUD's readouts are drawn from: each
 * rectangle of art, in the colours it is drawn in, has a place of its own
 * there, its edge repeated once round it, so that a pixel at its edge mixes
 * only its own texels.
 */
#ifndef STUNTRACEFX_ATLAS_H
#define STUNTRACEFX_ATLAS_H

#include <stdint.h>

#include "nshvc/nshvc.h"
#include "video/art.h"

/* the size x size (8 or 16) pixels of `art` at (sx, sy) in `colours` (entry 0 see-through), which `set` (0-8) names:
   its top left texel in the atlas */
void atlas_place(const ArtImage *art, int sx, int sy, int size, int set, const uint16_t colours[16], int *u, int *v);
nshvc_image atlas_texture(void);
/* what was placed goes to the texture: before the lists that read it are handed over */
void atlas_flush(void);
/* a picture begins: the atlas emptied if it is nearly full */
void atlas_frame(void);

#endif
