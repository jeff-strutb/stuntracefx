/*
 * polygon.c: the Super FX code of asm/stuntracefx/render/polygon.asm, written from it by
 * the generator.
 *
 * polygon.asm: the Super FX taking a polygon from its points to the screen:
 * gathered into vertex lists at $0688 and $082A, clipped against the screen
 * edges and the near plane, projected and written out at the word at $005A.
 * C: src/stuntracefx/render/polygon.c.
 */

#include "fx/fx.h"

