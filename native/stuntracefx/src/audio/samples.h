/*
 * samples.h: the game's sound data turned into what the synth plays: its
 * samples, stored as BRR (blocks of sixteen 4-bit values with a shift and a
 * predictor), decoded once to 16-bit PCM; and its instruments' envelopes,
 * stored as rates and levels, turned into steps a frame.
 */
#ifndef STUNTRACEFX_SAMPLES_H
#define STUNTRACEFX_SAMPLES_H

#include <stdint.h>

#include "audio/synth.h"

/* The sample whose blocks start at `brr` (up to `room` bytes: the blocks run
   to the one marked last), with its loop `loop_offset` bytes in. The same
   bytes give the same sample, made once. */
const SynthSample *sample_decode(const uint8_t *brr, uint32_t room, uint32_t loop_offset);

/* An envelope from the data's two forms: rise, fall, sustain level and
   sustain fall as rates; or one byte, a level or a rate of a steady move. */
SynthEnvelope envelope_from_rates(uint8_t rise, uint8_t fall, uint8_t sustain_level, uint8_t sustain_fall);
SynthEnvelope envelope_from_byte(uint8_t value);

/* The noise's rate as the data gives it (0-31), in Hz. */
float noise_hz_of(uint8_t rate);

#endif
