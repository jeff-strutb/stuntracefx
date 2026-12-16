/*
 * points.c: the Super FX code of asm/stuntracefx/render/points.asm, written from it by
 * the generator.
 *
 * points.asm: the Super FX's point records at $0826, ten bytes each: two
 * words at +0 and +2, then a point's X, Y, Z at +4, +6, +8. The points are
 * taken from the table at $0340 (three words each), picked by index bytes
 * in ROM and moved by the vector at $0026.
 * C: src/stuntracefx/render/points.c.
 */

#include "fx/fx.h"

