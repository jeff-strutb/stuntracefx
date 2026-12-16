/*
 * text_palettes.c: the text's palettes.
 *
 * A Super FX program writes the twelve four-byte palettes the text and pictures draw with at $70:2702 (FxWork's
 * text_palettes): a zero (the clear pixel), then three colours. FxTextDraw's $FE command picks one.
 */

#include <string.h>
#include "fx/fx.h"

static const uint8_t text_palettes[12][4] = {
    {0, 0x1F, 0x1B, 0x1E}, {0, 0xBF, 0xB7, 0xB6}, {0, 0xBF, 0xBC, 0xBD}, {0, 0xBF, 0xB5, 0xBB},
    {0, 0x1F, 0x5B, 0x58}, {0, 0xBF, 0xB2, 0xB3}, {0, 0x1E, 0x15, 0x14}, {0, 0x17, 0x19, 0x1A},
    {0, 0x17, 0x18, 0x1E}, {0, 0x17, 0x19, 0x1A}, {0, 0x17, 0x18, 0x15}, {0, 0x14, 0x15, 0x1E},
};

/* @routine 01:D1EB FxTextPalettesProgram: a program the S-CPU starts; the RAM bank 0, the table written byte by
   byte (STB, INC R1), then STOP. */
void FxTextPalettesProgram(void)
{
    memcpy(fx_work.text_palettes, text_palettes, sizeof text_palettes);
}
