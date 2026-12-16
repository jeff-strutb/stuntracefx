/*
 * fade.c: the race's fade, a level whose whole part is the brightness and
 * whose fraction is carried in $0D60. In and out by g.fade_out.
 */
#include "data/video_tables.h"
#include "system/state.h"
#include "video/video.h"

static uint16_t level_get(void) { return (uint16_t)(g.fade_level << 8 | g.fade_low); }
static void level_set(uint16_t v) { g.fade_level = (uint8_t)(v >> 8); g.fade_low = (uint8_t)v; }

static uint16_t fade_in_by(uint16_t step)
{
    uint16_t sum = (uint16_t)(level_get() + step);

    if (sum >= 0x0F00)
        sum = 0x0F00;
    level_set(sum);
    return sum;
}

/* $58 down a step; below 0 becomes the fade's end, bit 15 */
static uint16_t fade_out(void)
{
    uint16_t level = level_get();

    if (!(level & 0x8000))
        level = level >= 0x58 ? (uint16_t)(level - 0x58) : 0x8000;
    level_set(level);
    return level;
}

uint16_t FadeStepFixed(void)
{
    return g.fade_out ? fade_out() : fade_in_by(0x0098);
}

/* Fading in, the step for the present brightness. */
uint16_t FadeStep(void)
{
    if (g.fade_out)
        return fade_out();
    return fade_in_by(fade_in_step(g.fade_level));
}

/* The second colour-flash record's countdown. */
void ColourRecord1Countdown(void)
{
    if (g.slot_count == 0xFF) {
        g.slot_mask &= (uint8_t)~0x02;
        return;
    }
    g.slot_mask |= 0x02;
    g.slot[1].unused4 = 0;
    g.slot[1].unused5 = 2;
    g.slot[1].unused6 = 0xA7;
    g.slot[1].first = (uint8_t)(g.slot[1].value | 0xE0);
    if (!g.slot_count) {
        if (g.slot1_finished) {
            if (!g.slot[1].value) {
                g.slot_count--;
                return;
            }
            g.slot[1].value = (uint8_t)(g.slot[1].value - 2);
            return;
        }
        g.slot1_finished = 1;
    }
    g.slot[1].unused4 = 0;
    g.slot[1].unused6 = 0xE7;
    g.slot[1].first = 0xFF;
    g.slot_count--;
}
