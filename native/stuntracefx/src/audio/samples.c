/*
 * samples.c: BRR samples decoded to PCM, and envelopes as steps (samples.h).
 * Runs on the game thread, when sound data is loaded.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/samples.h"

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

/* One block's sixteen values, from the two before it (`hist`, the latest
   last), each 15 bits as the data's predictors work, kept in hist. */
static void block_decode(const uint8_t *b, int *hist, int16_t *out)
{
    int shift = b[0] >> 4, filter = (b[0] >> 2) & 3, i;

    for (i = 0; i < 16; i++) {
        int nib = (int8_t)((i & 1 ? b[1 + i / 2] << 4 : b[1 + i / 2]) & 0xF0) >> 4;
        int old = hist[1], older = hist[0], s;

        s = shift <= 12 ? (nib << shift) >> 1 : (nib >> 3) << 11;
        switch (filter) {
        case 1: s += old + ((-old) >> 4); break;
        case 2: s += 2 * old + ((-old * 3) >> 5) - older + (older >> 4); break;
        case 3: s += 2 * old + ((-old * 13) >> 6) - older + ((older * 3) >> 4); break;
        }
        s = s < -32768 ? -32768 : s > 32767 ? 32767 : s;
        s = (int16_t)(s << 1) >> 1;
        hist[0] = old;
        hist[1] = s;
        out[i] = (int16_t)(s * 2);
    }
}

#define KNOWN 2048
static struct { uint64_t hash; SynthSample sample; } known[KNOWN];
static int known_count;

const SynthSample *sample_decode(const uint8_t *brr, uint32_t room, uint32_t loop_offset)
{
    uint32_t blocks = 0, loop_block, first, length, i;
    uint64_t h = 14695981039346656037ull ^ loop_offset;
    int hist[2] = { 0, 0 }, looping, k;
    int16_t *buf, *pcm;
    SynthSample *s;

    while ((blocks + 1) * 9 <= room) {
        blocks++;
        if (brr[(blocks - 1) * 9] & 1)
            break;
    }
    if (!blocks)
        return NULL;
    for (i = 0; i < blocks * 9; i++)
        h = (h ^ brr[i]) * 1099511628211ull;
    for (k = 0; k < known_count; k++)
        if (known[k].hash == h)
            return &known[k].sample;
    if (known_count == KNOWN) {
        fprintf(stderr, "Stunt Race FX: more than %d sound samples\n", KNOWN);
        return NULL;
    }
    looping = (brr[(blocks - 1) * 9] & 3) == 3;
    loop_block = loop_offset / 9;
    if (loop_block >= blocks)
        loop_block = 0;
    first = blocks * 16;
    length = first + (looping ? (blocks - loop_block) * 16 : 0);
    buf = (int16_t *)calloc(length + 4, sizeof *buf);
    if (!buf)
        exit(70);
    pcm = buf + 1;
    for (i = 0; i < blocks; i++)
        block_decode(brr + i * 9, hist, pcm + i * 16);
    /* the loop once more, from where the first pass left the predictor: what
       every pass after the first plays */
    if (looping)
        for (i = loop_block; i < blocks; i++)
            block_decode(brr + i * 9, hist, pcm + first + (i - loop_block) * 16);
    for (i = 0; i < 3; i++)
        pcm[length + i] = looping ? pcm[first + i] : 0;
    s = &known[known_count].sample;
    known[known_count].hash = h;
    known_count++;
    s->pcm = pcm;
    s->length = length;
    s->loop = looping ? first : length;
    return s;
}
