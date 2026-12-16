/*
 * envelope.c: envelopes and the noise's rate as steps (envelope.h). Runs on
 * the audio thread, as the driver sets a voice.
 */
#include <math.h>
#include <string.h>

#include "audio/envelope.h"

/* How many frames apart the data's rates 0-31 step: 0 never. */
static const uint16_t rate_frames[32] = {
    0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80,
    64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1,
};

/* A level step of `amount` (of 2048) every rate's frames, as a step a frame. */
static float linear_step(int rate, float amount)
{
    return rate_frames[rate & 31] ? amount / 2048.0f / rate_frames[rate & 31] : 0;
}

/* The fall of 1/256 of the level every rate's frames, as the level kept a frame. */
static float curved_keep(int rate)
{
    return rate_frames[rate & 31] ? powf(255.0f / 256.0f, 1.0f / rate_frames[rate & 31]) : 1;
}

SynthEnvelope envelope_from_rates(uint8_t rise, uint8_t fall, uint8_t sustain_level, uint8_t sustain_fall)
{
    SynthEnvelope e;

    memset(&e, 0, sizeof e);
    e.kind = ENV_ADSR;
    e.rise = (rise & 15) == 15 ? 0.5f : linear_step((rise & 15) * 2 + 1, 32);
    e.fall = curved_keep((fall & 7) * 2 + 16);
    e.sustain = ((sustain_level & 7) + 1) / 8.0f;
    e.hold_fall = curved_keep(sustain_fall & 31);
    return e;
}

SynthEnvelope envelope_from_byte(uint8_t value)
{
    SynthEnvelope e;

    memset(&e, 0, sizeof e);
    if (!(value & 0x80)) {
        e.kind = ENV_LEVEL;
        e.level = (value & 0x7F) * 16 / 2048.0f;
        return e;
    }
    switch ((value >> 5) & 3) {
    case 0: e.kind = ENV_FALL_LINEAR; e.step = linear_step(value & 31, 32); break;
    case 1: e.kind = ENV_FALL_CURVED; e.step = curved_keep(value & 31); break;
    case 2: e.kind = ENV_RISE_LINEAR; e.step = linear_step(value & 31, 32); break;
    default: e.kind = ENV_RISE_BENT; e.step = linear_step(value & 31, 32); break;
    }
    return e;
}

float noise_hz_of(uint8_t rate)
{
    return rate_frames[rate & 31] ? (float)SYNTH_HZ / rate_frames[rate & 31] : 0;
}
