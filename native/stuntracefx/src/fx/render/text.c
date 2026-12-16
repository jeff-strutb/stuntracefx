/*
 * text.c: the Super FX code of asm/stuntracefx/render/text.asm, written from it by
 * the generator.
 *
 * text.asm: the Super FX drawing a string of text and pictures into the
 * screen it renders: glyphs from '0' up, $0D a new line, 0 the end, and the
 * commands $F5-$FF (position, palette, font, space, half line, pictures).
 * C: src/stuntracefx/render/text.c.
 */

#include <stddef.h>

#include "data/fx_data.h"
#include "fx/fx.h"

/*
 * @routine 01:D12F FxTextNotice
 * WHAT IT DOES: When bit 0 of $273C is set and there is a nearest car
 * ($2648) that is neither $2476 (the player) nor $2478, and its $264C is
 * not negative, draws its label (fx_notices, by the car's
 * number) at Y $68 and X = half of
 * $264A plus the screen centre ($34), held to 0..$3A - $11; $2732 is
 * cleared after.
 * HOW: Pushes R11 on the R10 stack; CMPs and MOVES for the tests; DIV2,
 * then BPL and CMP for the bounds; FxTextDraw. Returns by pulling R15.
 * Entry: R10 = stack; R11 = return address. Exit: as FxTextDraw, R0 = 0;
 * or, when nothing is drawn, R0 and R1 as the last test left them; S and
 * Z from R10; the last RAM address R10.
 */
static void text_draw(const uint8_t *text);

void FxTextNotice(void)
{
    uint16_t prev_text_arg;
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
                        {
                            uint16_t car = fx_rec(prev_text_arg)->car_number;

                            if (car < FX_NOTICES)
                                text_draw(fx_notices[car]);
                        }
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
}


/*
 * @routine 01:D307 FxTextProgram
 * WHAT IT DOES: The program the S-CPU starts to draw the string at $2732:
 * FxTextDraw with the R10 stack at $0240.
 * HOW: IWT R10, LINK, the jump, then STOP.
 * Entry: none. Exit: as FxTextDraw, R10 = $0240.
 */
void FxTextProgram(void)
{
    FxTextDraw();
}


/*
 * @routine 01:D311 FxTextDraw
 * WHAT IT DOES: Draws the string $2732 names from the position at
 * $2738/$273A: glyphs advance X by 20 (10 in the small font), $0D goes back
 * to the start X a line down; $FF sets the position (two bytes), $FE the
 * palette (one byte), $FD the font (one byte: 0 big, 32 lines, else small,
 * 16 lines), $FC a space (8, 4 in the small font), $F5 half a line down;
 * $FB, $FA, $F9, $F8, $F7 and $F6 draw pictures from the HUD sheet (120 x 32,
 * 120 x 16, 64 x 16, 120 x 24 twice, 16 x 24). Other bytes below '0' only
 * advance X. Nothing is drawn when $2732 is 0.
 */
/* where the pictures are in the HUD sheet */
enum { PICTURE_WIDE = 0x3700, PICTURE_LOW = 0x3B00, PICTURE_SHORT = 0x1810, PICTURE_SECOND = 0x3A00,
       PICTURE_MARK = 0x3D1C };

/* a glyph from '0' up, drawn from the HUD sheet; the row given back is the glyph's top again */
static void text_glyph(unsigned glyph, int small, uint16_t x, uint16_t *y, uint16_t line_height, const uint8_t *palette)
{
    if (glyph >= FX_GLYPHS)
        return;
    if (small) {
        FxDrawBitmap8x16Result r = FxDrawBitmap8x16(*y, x, palette, fx_glyph_at[1][glyph]);
        *y = (uint16_t)(r.next_row_y - line_height);
    } else {
        FxDrawBitmap16x32Result r = FxDrawBitmap16x32(*y, x, palette, fx_glyph_at[0][glyph]);
        *y = (uint16_t)(r.end_row_y - line_height);
    }
}

static void text_draw(const uint8_t *text)
{
    uint16_t text_x = fx_work.text_x, y = fx_work.text_y, x;
    uint16_t line_height = 0x0020;
    const uint8_t *palette = fx_work.text_palettes[0];
    int small = 0;

    fx_pen_options(0);
    if (!text)
        return;
    x = text_x;
    for (;;) {
        int c = (int8_t)*text++;

        if (c == 0)
            break;
        switch (c) {
        case -1:                    /* $FF: the position */
            x = text_x = text[0];
            y = text[1];
            text += 2;
            continue;
        case -2:                    /* $FE: the palette */
            palette = fx_work.text_palettes[*text++ % 12];  /* past the twelve it wraps */
            continue;
        case -3:                    /* $FD: the font */
            small = *text++ != 0;
            line_height = small ? 0x0010 : 0x0020;
            continue;
        case -4:                    /* $FC: a space */
            x = (uint16_t)(x + (small ? 4 : 8));
            continue;
        case -0x0B:                 /* $F5: half a line down */
            x = text_x;
            y = (uint16_t)(y + fx_div2(line_height));
            continue;
        case -5:                    /* $FB-$F6: pictures */
            y = FxDrawBitmap120x32(y, x, palette, PICTURE_WIDE).bottom_row_y;
            continue;
        case -6:
            y = FxDrawBitmap120x16(y, x, palette, PICTURE_LOW).next_row_y;
            continue;
        case -7:
            y = FxDrawBitmap64x16(y, x, palette, PICTURE_SHORT).final_row_y;
            continue;
        case -8:
            y = FxDrawBitmap120x24(y, x, palette, PICTURE_WIDE).end_row_y;
            continue;
        case -9:
            y = FxDrawBitmap120x24(y, x, palette, PICTURE_SECOND).end_row_y;
            continue;
        case -0x0A:
            y = FxDrawBitmap16x24(y, x, palette, PICTURE_MARK).next_y;
            continue;
        case 0x0D:                  /* a new line */
            x = text_x;
            y = (uint16_t)(y + line_height);
            continue;
        default:                    /* a glyph, or (below '0') only the advance */
            if (c >= 0x30)
                text_glyph((unsigned)(c - 0x30), small, x, &y, line_height, palette);
            x = (uint16_t)(x + (small ? 10 : 20));
            continue;
        }
    }
}

void FxTextDraw(void)
{
    text_draw(fx_work.text_notice ? fx_credit_string(fx_work.text_notice) : NULL);
}
