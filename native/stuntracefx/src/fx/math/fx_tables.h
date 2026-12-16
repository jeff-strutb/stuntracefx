/*
 * fx_tables.h: the math the Super FX logic does from its fixed tables (data/fx_data.h): the sine with its
 * interpolation, the arctangent and the reciprocals. The byte sine and cosine are data/race_tables.h's trig_sine and
 * trig_cosine.
 */
#ifndef STUNTRACEFX_FX_TABLES_H
#define STUNTRACEFX_FX_TABLES_H

#include <stdint.h>

#include "data/fx_data.h"
#include "fx/fx_rt.h"

/* the sine of `angle` (65536 a turn) in 1.15: the table's word at the angle's high byte, and the way to the next word
   by the low byte (the chip's FMULT of the low byte times 128 and the words' difference, its high word ROLled) */
static inline uint16_t fx_sine(uint16_t angle)
{
    uint16_t at = fx_sine_words[angle >> 8], next = fx_sine_words[(angle >> 8) + 1];
    uint32_t way = (uint32_t)((int32_t)(int16_t)(uint16_t)((angle & 0xFF) << 7) * (int16_t)(uint16_t)(next - at));

    return (uint16_t)((uint16_t)(way >> 15) + at);
}

static inline uint16_t fx_cosine(uint16_t angle) { return fx_sine((uint16_t)(angle + 0x4000)); }

/* the angle (65536 a turn) whose tangent is i / 256 */
static inline uint16_t fx_arctangent(uint8_t i) { return fx_arctangents[i]; }

/* $8000 / n (0 for n = 0); the sprites' texel steps */
static inline uint16_t fx_reciprocal(uint16_t n) { return fx_reciprocals[n & 0xFF]; }

#endif
