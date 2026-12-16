/*
 * text.c: the Super FX code of asm/stuntracefx/render/text.asm, written from it by
 * the generator.
 *
 * text.asm: the Super FX drawing a string of text and pictures into the
 * screen it renders: glyphs from '0' up, $0D a new line, 0 the end, and the
 * commands $F5-$FF (position, palette, font, space, half line, pictures).
 * C: src/stuntracefx/render/text.c.
 */

#include "fx/fx.h"

/*
 * @routine 01:D12F FxTextNotice
 * WHAT IT DOES: When bit 0 of $273C is set and there is a nearest car
 * ($2648) that is neither $2476 (the player) nor $2478, and its $264C is
 * not negative, draws its label (the string from the table at $01:D1CB,
 * by the word at $96 + the car, in ROM bank 1) at Y $68 and X = half of
 * $264A plus the screen centre ($34), held to 0..$3A - $11; $2732 is
 * cleared after.
 * HOW: Pushes R11 on the R10 stack; CMPs and MOVES for the tests; DIV2,
 * then BPL and CMP for the bounds; ROMB 1, GETB and GETBH for the string's
 * address; FxTextDraw. Returns by pulling R15.
 * Entry: R10 = stack; R11 = return address. Exit: as FxTextDraw, R0 = 0;
 * or, when nothing is drawn, R0 and R1 as the last test left them; S and
 * Z from R10; the last RAM address R10.
 */
FxTextNoticeResult FxTextNotice(uint16_t prev_text_arg, uint16_t *stack)
{
    uint16_t end_x;
    uint16_t near_x;
    uint16_t near_z;
    uint16_t text_x;
    uint16_t near_car;
    uint16_t text_x_max;
    uint16_t text_x_raw;
    uint16_t view_right;
    uint16_t notice_flags;
    uint16_t view_center_x;

    fx_spill(stack);
    notice_flags = fx_work.replay_flags;
    end_x = 1;
    if ((notice_flags & end_x) != 0) {
        near_car = fx_work.near_car;
        if (near_car != 0) {
            end_x = fx_work.player1;
            if (near_car != end_x) {
                end_x = fx_work.player2;
                if (near_car != end_x) {
                    prev_text_arg = near_car;
                    near_x = fx_work.near_x;
                    if (!(near_x & 0x8000)) {
                        near_z = fx_work.near_z;
                        view_center_x = fx_work.view_centre_x;
                        text_x_raw = (uint16_t)(fx_div2(near_z) + view_center_x);
                        text_x = text_x_raw;
                        if (!(text_x_raw & 0x8000)) {
                        } else {
                            text_x = 0;
                        }
                        view_right = fx_work.view_right;
                        text_x_max = (uint16_t)(view_right - 0x0011);
                        if ((uint16_t)(text_x - text_x_max) & 0x8000) {
                        } else {
                            text_x = text_x_max;
                        }
                        fx_work.text_x = text_x;
                        fx_work.text_y = 0x0068;
                        fx_work.text_bank = 1;
                        fx_romb(1);
                        /* $01:D1CB: each car's message, by its number */
                        fx_work.text_notice = fx_rom_word_in(1, (uint16_t)(0xD1CB + 2 * fx_rec(prev_text_arg)->car_number));
                        { FxTextDrawResult r_ = FxTextDraw(text_x_max, stack); end_x = r_.end_x; prev_text_arg = r_.end_y; };
                        fx_work.text_notice = 0;
                    } else {
                    }
                } else {
                }
            } else {
            }
        } else {
        }
    } else {
    }
    fx_unspill(stack);
    return (FxTextNoticeResult){end_x, prev_text_arg};
}


/*
 * @routine 01:D307 FxTextProgram
 * WHAT IT DOES: The program the S-CPU starts to draw the string at $2732:
 * FxTextDraw with the R10 stack at $0240.
 * HOW: IWT R10, LINK, the jump, then STOP.
 * Entry: none. Exit: as FxTextDraw, R10 = $0240.
 */
void FxTextProgram(uint16_t text_ptr)
{
    uint16_t stack_top;
    uint16_t *stack = &stack_top;

    *stack = 0x0240;
    FxTextDraw(text_ptr, stack);
    return;
}


/*
 * @routine 01:D311 FxTextDraw
 * WHAT IT DOES: Draws the string at the address in $2732 (ROM bank $2734)
 * from the position at $2738/$273A: glyphs advance X by 20 (10 in the small
 * font), $0D goes back to the start X a line down; $FF sets the position
 * (two bytes), $FE the palette (one byte: $2702 + 4 * it), $FD the font
 * (one byte: 0 big, 32 lines, else small, 16 lines), $FC a space (8, 4 in
 * the small font), $F5 half a line down; $FB, $FA, $F9, $F8, $F7 and $F6
 * draw pictures from bank $15 ($3700 120 x 32, $3B00 120 x 16, $1810 64 x
 * 16, $3700 and $3A00 120 x 24, $3D1C 16 x 24). Other bytes below '0' only
 * advance X. Nothing is drawn when $2732 is 0.
 * HOW: Pushes R11 on the R10 stack. RAMB 0, CMODE 0, R9 = $2702. R8 walks
 * the string: each byte is read by setting R14 to it in the string's bank
 * (ROMB from $2734 each time), GETB, SEX. Commands are CMPs against bytes
 * IBT sign-extends; their bytes are read through R14. A glyph's bitmap
 * offset comes from ROM bank 1 ($F4D2 big, $F52E small) and is drawn by
 * FxDrawBitmap16x32 or FxDrawBitmap8x16. At the end RPIX writes out the
 * pixel caches. Returns by pulling R15.
 * Entry: R10 = stack; R11 = return address. Exit: R0 the pixel RPIX read
 * at (R1, R2); R4, R2 the position reached; R7 the line start X; R5, R6
 * the font; R8 past the string; R9 the palette; the rest as the last
 * drawing left them; S and Z from R10; the last RAM address R10. R14 and
 * the ROM buffer move as on the Super FX.
 */
/* a glyph from '0' up: its bitmap's place from bank 1 ($F52E small, $F4D2 big), drawn from bank $15; the row
   given back is the glyph's top again */
static void text_glyph(uint16_t glyph, int small, uint16_t x, uint16_t *y, uint16_t *right, uint16_t line_height, uint16_t palette)
{
    uint16_t at = (uint16_t)(fx_rom_word_in(1, (uint16_t)((small ? 0xF52E : 0xF4D2) + 2 * glyph)) - 0x8000);

    fx_romb(1);
    fx_romb(0x15);
    if (small) {
        FxDrawBitmap8x16Result r = FxDrawBitmap8x16(*y, x, palette, at);
        *right = r.right_x;
        *y = (uint16_t)(r.next_row_y - line_height);
    } else {
        FxDrawBitmap16x32Result r = FxDrawBitmap16x32(*y, x, palette, at);
        *right = r.end_x;
        *y = (uint16_t)(r.end_row_y - line_height);
    }
}

FxTextDrawResult FxTextDraw(uint16_t entry_x, uint16_t *stack)
{
    uint16_t text_x = fx_work.text_x, y = fx_work.text_y, x, at = fx_work.text_notice;
    uint16_t line_height = 0x0020, palette = 0x2702;
    int small = 0;

    fx_spill(stack);
    fx_cmode(0);
    if (at != 0) {
        x = text_x;
        for (;;) {
            uint8_t bank = (uint8_t)fx_work.text_bank;
            int16_t c;

            fx_romb(bank);
            c = (int8_t)fx_rom_read(bank, at);
            at = (uint16_t)(at + 1);
            if (c == 0)
                break;
            switch (c) {
            case -1:                    /* $FF: the position */
                x = text_x = fx_rom_read(bank, at);
                y = fx_rom_read(bank, (uint16_t)(at + 1));
                at = (uint16_t)(at + 2);
                continue;
            case -2:                    /* $FE: the palette */
                palette = (uint16_t)(0x2702 + 4 * fx_rom_read(bank, at));
                at = (uint16_t)(at + 1);
                continue;
            case -3:                    /* $FD: the font */
                small = fx_rom_read(bank, at) != 0;
                line_height = small ? 0x0010 : 0x0020;
                at = (uint16_t)(at + 1);
                continue;
            case -4:                    /* $FC: a space */
                x = (uint16_t)(x + (small ? 4 : 8));
                continue;
            case -0x0B:                 /* $F5: half a line down */
                x = text_x;
                y = (uint16_t)(y + fx_div2(line_height));
                continue;
            case -5: {                  /* $FB-$F6: pictures from bank $15 */
                fx_romb(0x15);
                FxDrawBitmap120x32Result r = FxDrawBitmap120x32(y, x, palette, 0xB700);
                entry_x = r.right_x; y = r.bottom_row_y;
                continue;
            }
            case -6: {
                fx_romb(0x15);
                FxDrawBitmap120x16Result r = FxDrawBitmap120x16(y, x, palette, 0xBB00);
                entry_x = r.right_x; y = r.next_row_y;
                continue;
            }
            case -7: {
                fx_romb(0x15);
                FxDrawBitmap64x16Result r = FxDrawBitmap64x16(y, x, palette, 0x9810);
                entry_x = r.right_x; y = r.final_row_y;
                continue;
            }
            case -8: {
                fx_romb(0x15);
                FxDrawBitmap120x24Result r = FxDrawBitmap120x24(y, x, palette, 0xB700);
                entry_x = r.end_x; y = r.end_row_y;
                continue;
            }
            case -9: {
                fx_romb(0x15);
                FxDrawBitmap120x24Result r = FxDrawBitmap120x24(y, x, palette, 0xBA00);
                entry_x = r.end_x; y = r.end_row_y;
                continue;
            }
            case -0x0A: {
                fx_romb(0x15);
                FxDrawBitmap16x24Result r = FxDrawBitmap16x24(y, x, palette, 0xBD1C);
                entry_x = r.end_x; y = r.next_y;
                continue;
            }
            case 0x0D:                  /* a new line */
                x = text_x;
                y = (uint16_t)(y + line_height);
                continue;
            default:                    /* a glyph, or (below '0') only the advance */
                if (c >= 0x30)
                    text_glyph((uint16_t)(c - 0x30), small, x, &y, &entry_x, line_height, palette);
                x = (uint16_t)(x + (small ? 10 : 20));
                continue;
            }
        }
    }
    fx_rpix((uint8_t)entry_x, (uint8_t)y);
    fx_unspill(stack);
    return (FxTextDrawResult){entry_x, y};
}

