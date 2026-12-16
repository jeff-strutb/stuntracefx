/*
 * fx_tables.h: the cartridge tables the Super FX logic reads at fixed places, by name. They stay in the cartridge's
 * image (data/cart.h), where extract_assets.py puts them. The chip read them through its ROM cursor (R14 and the ROM
 * buffer, ROMBR = 0); these read them straight, so they leave the cursor as it was, and nothing after them reads the
 * cursor before setting it again (a build with FX_CHECK_ROM asserts that). The byte sine and cosine at $00:96FE and
 * $00:973E are data/race_tables.h's trig_sine and trig_cosine.
 */
#ifndef STUNTRACEFX_FX_TABLES_H
#define STUNTRACEFX_FX_TABLES_H

#include <stdint.h>

#include "data/cart.h"
#include "fx/fx_rt.h"

/* $00:983E: the sine of i / 256 of a turn in 1.15, 257 words (the last the first again) */
static inline uint16_t fx_sine_word(unsigned i)
{
    FX_CURSOR_PASSED();
    return cart16(0x00, (uint16_t)(0x983E + 2 * i));
}

/* the sine of `angle` (65536 a turn) in 1.15: the table's word at the angle's high byte, and the way to the next word
   by the low byte (the chip's FMULT of the low byte times 128 and the words' difference, its high word ROLled) */
static inline uint16_t fx_sine(uint16_t angle)
{
    uint16_t at = fx_sine_word(angle >> 8), next = fx_sine_word((angle >> 8) + 1u);
    uint32_t way = (uint32_t)((int32_t)(int16_t)(uint16_t)((angle & 0xFF) << 7) * (int16_t)(uint16_t)(next - at));

    return (uint16_t)((uint16_t)(way >> 15) + at);
}

static inline uint16_t fx_cosine(uint16_t angle) { return fx_sine((uint16_t)(angle + 0x4000)); }

/* $00:9E40: the angle (65536 a turn) whose tangent is i / 256, 256 words */
static inline uint16_t fx_arctangent(uint8_t i)
{
    FX_CURSOR_PASSED();
    return cart16(0x00, (uint16_t)(0x9E40 + 2 * i));
}

/* $00:94A0: $8000 / n (0 for n = 0), a word for each n; the sprites' texel steps */
static inline uint16_t fx_reciprocal(uint16_t n)
{
    FX_CURSOR_PASSED();
    return cart16(0x00, (uint16_t)(0x94A0 + 2 * n));
}

#endif
