/*
 * raster.c: the Super FX code of asm/stuntracefx/render/raster.asm, written from it by
 * the generator.
 *
 * raster.asm: the Super FX drawing the frame's queued shapes (flat
 * polygons, lines, textured polygons) from the draw list at $70:08AA into
 * its screen buffer, and the steps that feed it: a shape's points gathered
 * and projected (01:98D7) and clipped to the screen's edges (01:9F01-A661).
 * C: src/stuntracefx/render/raster.c, which describes the list's entries.
 */

#include "fx/fx.h"

/*
 * @routine 01:A931 FxDrawList
 * WHAT IT DOES: Draws the frame's queued shapes, the list at $08AA up to
 * the word at $005C: flat polygons, lines and textured polygons (raster.c
 * describes the entries), each into the Super FX's screen with PLOT; then
 * empties the list ($005C = $08AA). An empty list returns at once.
 * HOW: R0 = $08AA - $005C; equal, JMP R11. Else pushes R11 on the R10
 * stack and keeps R10 at $005E, writes a 0 word (the end) at the list's
 * end, $005C = $08AA, ROMB 0. For each entry (A950): the type byte (LDB,
 * SEX), less 3; BMI, with INC R0 in its delay slot, to
 * FxDrawListDispatch. A flat polygon (A95C) CACHEs, COLOR $70 then CMODE
 * 0 and COLOR its colour, copies its vertices below the entry (finding
 * the top and bottom rows: R2, R8, R6 at the top one's copy) and, less
 * than two rows high, draws one row (AA74); else R6 walks the left edges
 * forward, R5 the right ones back (A9D0, AA0D), each edge's x slope from
 * the reciprocal of its height at $00:94A0 (LMULT), and the rows between
 * are drawn (AA3F) while R11 AND R3, the rows left on each edge, is not 0.
 * Each shape leaves $005C at the next entry and jumps back to A950.
 * Entry: R10 = stack; R11 = return address. Exit: an empty list: R0 = 0,
 * R1 = $08AA, flags from the SUB. Else R1 = $08AA, R0 = the ROM bank
 * from $001C, R10 = $005E - 2, the last RAM address R10, S and Z from
 * DEC R10; the rest as the last shape drawn leaves them. R14, the ROM
 * buffer, the colour and plot options move as on the Super FX.
 */
/* FxDrawList: in fx/fx_draw.c, as shapes for the GPU. */

