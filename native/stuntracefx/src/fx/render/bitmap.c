/*
 * bitmap.c: the Super FX's small bitmaps from ROM (asm/stuntracefx/render/bitmap.asm): two bits a pixel, four pixels
 * a byte from bit 0 up, each pixel's colour one of a four-byte palette in RAM. The rows are 32 bytes apart in the
 * ROM bank the caller chose (ROMBR); each goes to the renderer whole (fx_bitmap_row). The colour register is left on
 * the last pixel's colour, as the chip's PLOTs left it.
 */

#include "fx/fx.h"

static void bitmap_draw(uint16_t x, uint16_t y, uint16_t width, uint16_t rows, uint16_t palette, uint16_t at)
{
    uint8_t last = 0;
    uint16_t r;

    for (r = 0; r < rows; r++, at = (uint16_t)(at + 32)) {
        fx_bitmap_row(x, (uint16_t)(y + r), width, palette, at);
        last = fx_rom_read(fxs.rombr, (uint16_t)(at + width / 4 - 1));
    }
    fx_color(fx_ldb((uint16_t)(palette + (last >> 6 & 3))));
}

/* @routine 01:D4E4 FxDrawBitmap16x32: a 16 x 32 bitmap at R14 with its top left at (R4, R2), through the palette
   at R9; gives the right edge and the row under it */
FxDrawBitmap16x32Result FxDrawBitmap16x32(uint16_t row_y, uint16_t start_x, uint16_t palette_ptr, uint16_t rom_at)
{
    bitmap_draw(start_x, row_y, 16, 32, palette_ptr, rom_at);
    return (FxDrawBitmap16x32Result){(uint16_t)(start_x + 16), (uint16_t)(row_y + 32)};
}

/* @routine 01:D5D2 FxDrawBitmap8x16 */
FxDrawBitmap8x16Result FxDrawBitmap8x16(uint16_t row_y, uint16_t left_x, uint16_t palette_addr, uint16_t rom_at)
{
    bitmap_draw(left_x, row_y, 8, 16, palette_addr, rom_at);
    return (FxDrawBitmap8x16Result){(uint16_t)(left_x + 8), (uint16_t)(row_y + 16)};
}

/* @routine 01:D652 FxDrawBitmap120x48 */
void FxDrawBitmap120x48(uint16_t row_y, uint16_t left_x, uint16_t palette_ptr, uint16_t rom_at)
{
    bitmap_draw(left_x, row_y, 120, 48, palette_ptr, rom_at);
}

/* @routine 01:DCD6 FxDrawBitmap120x24 */
FxDrawBitmap120x24Result FxDrawBitmap120x24(uint16_t row_y, uint16_t left_x, uint16_t palette_ptr, uint16_t rom_at)
{
    bitmap_draw(left_x, row_y, 120, 24, palette_ptr, rom_at);
    return (FxDrawBitmap120x24Result){(uint16_t)(left_x + 120), (uint16_t)(row_y + 24)};
}

/* @routine 01:E35A FxDrawBitmap120x32 */
FxDrawBitmap120x32Result FxDrawBitmap120x32(uint16_t row_y, uint16_t left_x, uint16_t palette_ptr, uint16_t rom_at)
{
    bitmap_draw(left_x, row_y, 120, 32, palette_ptr, rom_at);
    return (FxDrawBitmap120x32Result){(uint16_t)(left_x + 120), (uint16_t)(row_y + 32)};
}

/* @routine 01:E9DE FxDrawBitmap120x16 */
FxDrawBitmap120x16Result FxDrawBitmap120x16(uint16_t row_y, uint16_t left_x, uint16_t palette_ptr, uint16_t rom_at)
{
    bitmap_draw(left_x, row_y, 120, 16, palette_ptr, rom_at);
    return (FxDrawBitmap120x16Result){(uint16_t)(left_x + 120), (uint16_t)(row_y + 16)};
}

/* @routine 01:F062 FxDrawBitmap64x16 */
FxDrawBitmap64x16Result FxDrawBitmap64x16(uint16_t row_y, uint16_t left_x, uint16_t palette_ptr, uint16_t rom_at)
{
    bitmap_draw(left_x, row_y, 64, 16, palette_ptr, rom_at);
    return (FxDrawBitmap64x16Result){(uint16_t)(left_x + 64), (uint16_t)(row_y + 16)};
}

/* @routine 01:F3E4 FxDrawBitmap16x24 */
FxDrawBitmap16x24Result FxDrawBitmap16x24(uint16_t top_left_y, uint16_t top_left_x, uint16_t palette, uint16_t rom_at)
{
    bitmap_draw(top_left_x, top_left_y, 16, 24, palette, rom_at);
    return (FxDrawBitmap16x24Result){(uint16_t)(top_left_x + 16), (uint16_t)(top_left_y + 24)};
}
