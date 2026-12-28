/*
 * effects.c: the Super FX's short-lived screen effects (asm/stuntracefx/render/effects.asm).
 *
 * Sixteen haze effects (FxWork's hazes at $2688): the drops of water on the windscreen from inside the car, in standing
 * water or rain. Each is a time counted down (0 a free slot) and a place on the original's view, and shows a 16 x 16
 * patch of the picture bent through a drop's shape for its time. Their state is kept here as the original kept it; the
 * 3D is on the GPU, so the drops are drawn over it by the screen (video/race_drops.c), in place of the original's
 * reading its picture back and plotting it moved (FxHazeSample, FxHazePlot).
 */

#include "fx/fx.h"
#include "fx/fx_draw.h"
#include "fx/fx_face.h"
#include "fx/fx_view.h"
#include "system/state.h"

/* The original's view, which the drops' places are on: a player's 208 x 128, or 144 x 80 of two. */
static void drops_view(int *width, int *height)
{
    *width = g.split_screen ? 144 : 208;
    *height = g.split_screen ? 80 : 128;
}


/*
 * @routine 01:C060 FxEffectsAge
 * Counts down the time of each effect in use and frees those outside the original's view less a margin of 8 (the left
 * and top limits inclusive, the right and bottom exclusive; its right edge is the view's last column).
 */
void FxEffectsAge(void)
{
    int width, height;
    FxHaze *e;

    drops_view(&width, &height);
    for (e = fx_work.hazes; e < fx_work.hazes + FX_HAZES; e++) {
        if (e->time == 0)
            continue;
        e->time--;
        if (e->x < 8 || e->x >= width - 1 - 8 || e->y < 8 || e->y >= height - 8)
            e->time = e->kind = 0;
    }
}

/*
 * @routine 01:BF6D FxEffectsRun
 * With bit 14 of the camera flags ($2736: the view from inside the car), starts new effects (as many as the view car's
 * speed over 8, at most $26EE; none when it is negative), ages them and draws them. A picture between two steps draws
 * the step's; one from another view than the game's (race/overhead.c) has no windscreen.
 */
void FxEffectsRun(void)
{
    uint16_t speed, count = 0;
    int carry = 0;

    if (!(fx_work.camera_flags & 0x4000))
        return;
    if (!fx_draw_tweening()) {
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
    }
    if (!fx_view_on())
        FxEffectsDraw();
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
 * Gives the picture each effect in use to draw: its place on the original's view spread over the view as it is now, and
 * its size grown with it, as much as the lesser way.
 */
void FxEffectsDraw(void)
{
    float left, right, top, bottom, across, down;
    int width, height;
    FxHaze *e;

    drops_view(&width, &height);
    fx_face_view_rect(&left, &right, &top, &bottom);
    across = (right - left) / (float)width;
    down = (bottom - top) / (float)height;
    for (e = fx_work.hazes; e < fx_work.hazes + FX_HAZES; e++)
        if (e->time != 0)
            fx_draw_drop(e->time, left + (float)e->x * across, top + (float)e->y * down, across < down ? across : down);
}
