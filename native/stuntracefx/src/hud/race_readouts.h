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
    uint16_t id;                        /* the readout and the glyph's place in it: the same glyph in two pictures */
    uint16_t name;
    uint8_t size, palette, hflip, vflip;
    uint8_t player;                     /* two players: whose (0 the first, the top or left half) */
    uint8_t behind;                     /* two players: the 3D's, not the HUD's (the start lamp): shown only over the view */
    int x, y;
} HudGlyph;

/* a place's X byte as the start lamp's slide takes it: at $B0 on parked off the screen (7E:B005) */
static inline uint8_t SpriteYOnScreen(uint8_t y) { return y >= 0xB0 ? 0xF0 : y; }

/* the readouts as they stand, placed for the whole window, in drawing order (the later over the earlier): at most
   `max`; the count */
int race_readouts(HudGlyph *out, int max);
/* the two-player race's readouts (race_two_readouts.c), each player's on the original's 256 x 224 screen as the
   original laid them, not yet placed for the window; in drawing order; the count */
int race_two_readouts(HudGlyph *out, int max);

#endif
