/*
 * effects.c: the Super FX's short-lived screen effects (asm/stuntracefx/render/effects.asm).
 *
 * Sixteen haze effects (FxWork's hazes at $2688): each a time counted down (0 a free slot), a place on the screen,
 * and drawn as a 16 x 16 patch of the screen read back moved by a shape of the time's (FxHazeSample, FxHazePlot).
 */

#include "fx/fx.h"
#include "fx/fx_scripts.h"

/* the haze's pixels read back, each with where it goes (the chip listed them at $0342, counted at $0340) */
typedef struct {
    uint16_t colour;
    uint8_t x, y;
} HazePixel;
static HazePixel haze[256];


/*
 * @routine 01:C060 FxEffectsAge
 * Counts down the time of each effect in use and frees those outside the view less a margin of 8 (the left and top
 * limits inclusive, the right and bottom exclusive).
 */
void FxEffectsAge(void)
{
    uint16_t left = (uint16_t)(fx_work.view_left + 8), right = (uint16_t)(fx_work.view_right - 8);
    uint16_t top = (uint16_t)(fx_work.view_top + 8), bottom = (uint16_t)(fx_work.view_bottom - 8);
    FxHaze *e;

    for (e = fx_work.hazes; e < fx_work.hazes + FX_HAZES; e++) {
        if (e->time == 0)
            continue;
        e->time--;
        if ((int16_t)(e->x - left) < 0 || (int16_t)(e->x - right) >= 0
            || (int16_t)(e->y - top) < 0 || (int16_t)(e->y - bottom) >= 0)
            e->time = e->kind = 0;
    }
}

/*
 * @routine 01:BF6D FxEffectsRun
 * With bit 14 of the camera flags ($2736), starts new effects (as many as the view car's speed over 8, at most
 * $26EE; none when it is negative), ages them and draws them.
 */
void FxEffectsRun(void)
{
    uint16_t speed, count = 0;
    int carry = 0;

    if (!(fx_work.camera_flags & 0x4000))
        return;
    speed = fx_rec(fx_work.view_record)->speed;
    if (!(speed & 0x8000)) {
        count = (uint16_t)(speed >> 3);
        carry = fx_work.effect_max >= count;
        if ((int16_t)(fx_work.effect_max - count) < 0)
            count = fx_work.effect_max;
    }
    if (count != 0)
        FxEffectsSpawn(count, carry);
    FxEffectsAge();
    FxEffectsDraw();
}

/*
 * @routine 01:BFB7 FxHazeSample
 * Reads the pixels of a 16 x 16 shape at (x, y), each row moved down or up by its own offset, and lists the ones the
 * shape covers with where each goes back: x - 8 + its column, y - 8 + its row. The list starts afresh; their number is
 * added to the haze's count. The shape for the time is found at
 * $08:F92E + 4 * time: sixteen signed row offsets and 256 signed column offsets (0 skips the pixel).
 */
void FxHazeSample(uint16_t time, uint16_t x, uint16_t y)
{
    uint16_t cols = fx_haze_pattern(time).cols, rows = fx_haze_pattern(time).rows;
    uint16_t back_y = (uint16_t)(y - 8), n = 0;
    int r, c;

    fx_work.turned_point[0] = x;
    fx_work.turned_point[1] = (uint16_t)(x - 8);
    fx_romb(8);
    for (r = 0; r < 16; r++, back_y++) {
        uint16_t row_y = (uint16_t)((int8_t)fx_rom_byte(rows++) + y);

        for (c = 0; c < 16; c++) {
            int8_t move = (int8_t)fx_rom_byte(cols++);

            if (move == 0)
                continue;
            if (n < sizeof haze / sizeof haze[0]) {
                haze[n].colour = fx_rpix((uint8_t)(move + x), (uint8_t)row_y);
                haze[n].x = (uint8_t)(x - 8 + c);
                haze[n].y = (uint8_t)back_y;
            }
            n++;
        }
    }
    fx_work.haze_count = (uint16_t)(fx_work.haze_count + n);
}

/*
 * @routine 01:C039 FxHazePlot
 * Plots back the pixels FxHazeSample listed, each at its place, colour 0 plotted too (CMODE 1): the patch of screen
 * drawn again moved, a shimmer.
 */
void FxHazePlot(void)
{
    uint16_t i, n = fx_work.haze_count;

    if (n == 0)
        return;
    fx_pen_options(1);
    for (i = 0; i < n && i < sizeof haze / sizeof haze[0]; i++) {
        fx_pen_colour((uint8_t)haze[i].colour);
        fx_plot(haze[i].x, haze[i].y);
    }
}

/*
 * @routine 01:C130 FxEffectsSpawn
 * Starts an effect in each free one of the first count slots: time 8, its kind 1 or 2 at random, and its place the
 * low and high bytes of a random word. The carry the random steps start with is the caller's, a slot in use clears
 * it, and each step leaves its own.
 */
void FxEffectsSpawn(uint16_t count, int carry)
{
    uint16_t seed = fx_work.effects_seed, word;
    FxHaze *e;

    for (e = fx_work.hazes; count != 0; e++, count--) {
        if (e->time != 0) {
            carry = 0;
            continue;
        }
        e->time = 8;
        e->kind = (uint8_t)((fx_effects_random(&seed, &carry) & 1) + 1);
        word = fx_effects_random(&seed, &carry);
        e->x = word & 0xFF;
        e->y = word >> 8;
    }
    fx_work.effects_seed = seed;
}

/*
 * @routine 01:C175 FxEffectsDraw
 * Draws each effect in use: FxHazeSample at its place with its time, then FxHazePlot.
 */
void FxEffectsDraw(void)
{
    FxHaze *e;

    for (e = fx_work.hazes; e < fx_work.hazes + FX_HAZES; e++) {
        if (e->time == 0)
            continue;
        fx_work.haze_count = 0;
        FxHazeSample(e->time, e->x, e->y);
        FxHazePlot();
    }
}
