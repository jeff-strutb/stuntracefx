/*
 * envelope.h: the instruments' envelopes, stored as rates and levels, turned
 * into the synth's steps a frame. The driver's rules change these values as
 * sounds play, so they are turned as a voice is set.
 */
#ifndef STUNTRACEFX_ENVELOPE_H
#define STUNTRACEFX_ENVELOPE_H

#include <stdint.h>

#include "audio/synth.h"

/* An envelope from the data's two forms: rise, fall, sustain level and
   sustain fall as rates; or one byte, a level or a rate of a steady move. */
SynthEnvelope envelope_from_rates(uint8_t rise, uint8_t fall, uint8_t sustain_level, uint8_t sustain_fall);
SynthEnvelope envelope_from_byte(uint8_t value);

/* The noise's rate as the data gives it (0-31), in Hz. */
float noise_hz_of(uint8_t rate);

#endif
