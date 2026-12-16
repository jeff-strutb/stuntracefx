/*
 * race_readouts.h: the one-player race's readouts, from the race's state
 * (race_readouts.c).
 */
#ifndef STUNTRACEFX_RACE_READOUTS_H
#define STUNTRACEFX_RACE_READOUTS_H

#include <stdint.h>

/* one character of the race's sprite art (0-511) at a place in the window's pixels: 8 x 8 (size 1) or 16 x 16 (size 2,
   characters name, name + 1, name + 16, name + 17), in colours 128 + 16 * palette */
typedef struct {
    uint16_t name;
    uint8_t size, palette, hflip, vflip;
    int x, y;
} HudGlyph;

/* the readouts as they stand, placed for the whole window, in drawing order (the later over the earlier): at most
   `max`; the count */
int race_readouts(HudGlyph *out, int max);

/* the sprite table's entry `slot` holds what a readout now draws, in the race's whole window: that sprite is not
   drawn there (the two-player screen and the results' page still draw from the table) */
int race_readouts_slot(int slot);

#endif
