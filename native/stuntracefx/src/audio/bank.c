/*
 * bank.c: a sound memory image made into the bank the driver plays from: its
 * tables read into native tables, its samples decoded, the effects' noise
 * made. Run on the game thread when a load ends.
 */
#include <string.h>

#include "audio/samples.h"
#include "driver.h"
#include "music.h"

/*
 * The original's source $23 is 28 blocks at $FF00 that the driver rewrites
 * with its noise generator while they play. Samples here do not change once
 * made, so each header the sound effects ask for ($FD) gets one long noise
 * made once, from the same generator and the same masks, at the original's
 * four steps a block. A header without the loop flag keeps the 28 blocks, so
 * that the voice stops when the original's would. One period of the
 * generator (32,767 steps, about 8,192 blocks).
 */
#define NOISE_LONG_BLOCKS 8192
#define NOISE_SHORT_BLOCKS 28
static uint8_t noise_data[NOISE_LONG_BLOCKS * 9];

static const SynthSample *noise_make(uint8_t header)
{
    uint32_t blocks = (header & 2) ? NOISE_LONG_BLOCKS : NOISE_SHORT_BLOCKS;
    uint32_t b, at = 0;
    uint16_t lfsr = (uint16_t)(header << 8 | 1);
    int step;

    for (b = 0; b < blocks; b++) {
        noise_data[at++] = b + 1 == blocks ? (uint8_t)(header | 1) : header;
        for (step = 0; step < 4; step++) {
            uint8_t hi = (uint8_t)(lfsr >> 8), lo = (uint8_t)lfsr;
            uint8_t in = (uint8_t)(((hi >> 6) ^ (hi >> 5)) & 1);

            lfsr = (uint16_t)((uint16_t)(hi << 1 | lo >> 7) << 8 | (uint8_t)(lo << 1 | in));
            noise_data[at++] = (uint8_t)(((lfsr >> 8) & 0xD0) | 0x11);
            noise_data[at++] = (uint8_t)((lfsr & 0xFF) | 0x11);
        }
    }
    return sample_decode(noise_data, at, 0);
}

/* The headers the bank's sound effects use: each script sets sample $23 and
   then its header. */
static void noise_samples_make(SoundBank *b, const uint8_t *image)
{
    uint32_t i;

    memset(b->noise, 0, sizeof b->noise);
    for (i = 0; i + 3 < 0x10000; i++) {
        if (image[i] == 0xE3 && image[i + 1] == 0x23 && image[i + 2] == 0xFD) {
            uint8_t header = (uint8_t)(image[i + 3] & 0xFE);

            if (!b->noise[header >> 1])
                b->noise[header >> 1] = noise_make(header);
        }
    }
}

/* where the tables sit in a sound memory image */
enum {
    INSTRUMENTS = 0x0590,       /* 6 bytes each */
    GATES = 0x0650,
    VELOCITIES = 0x0658,
    EFFECTS = 0x0702,
    SONGS = 0x07F4,
    SAMPLE_DIRECTORY = 0x3F00,  /* start and loop, 4 bytes each */
    FIR_SETS = 0x3FAA,
    COUNTDOWN_A = 0xCB10,
    POSITION_PITCH = 0xEE20,
    POSITION_SIDES = 0xEE30,
    COUNTDOWN_B = 0xEE40
};

/* Positions wrap at the image's end, as the sound CPU's addresses did. */
static uint8_t byte_at(const uint8_t *image, uint32_t at) { return image[at & 0xFFFF]; }
static uint16_t word_at(const uint8_t *image, uint32_t at)
{
    return (uint16_t)(byte_at(image, at) | byte_at(image, at + 1) << 8);
}

static void tables_read(SoundBank *b, const uint8_t *image)
{
    int i, k;

    for (i = 0; i < 256; i++) {
        uint32_t at = INSTRUMENTS + (uint32_t)i * 6;
        Instrument *in = &b->instruments[i];

        in->sample = byte_at(image, at);
        in->adsr1 = byte_at(image, at + 1);
        in->adsr2 = byte_at(image, at + 2);
        in->gain = byte_at(image, at + 3);
        in->pitch_scale = (uint16_t)(byte_at(image, at + 4) << 8 | byte_at(image, at + 5));
        b->songs[i] = word_at(image, SONGS + (uint32_t)i * 2);
        for (k = 0; k < 8; k++)
            b->fir_sets[i][k] = (int8_t)byte_at(image, FIR_SETS + (uint32_t)i * 8 + k);
    }
    for (i = 0; i < 8; i++) {
        b->gates[i] = image[GATES + i];
        b->position_pitch[i] = word_at(image, POSITION_PITCH + (uint32_t)i * 2);
    }
    for (i = 0; i < 16; i++) {
        b->velocities[i] = image[VELOCITIES + i];
        b->position_sides[i][0] = image[POSITION_SIDES + i * 2];
        b->position_sides[i][1] = image[POSITION_SIDES + i * 2 + 1];
    }
    for (i = 0; i < 128; i++)
        b->effects[i] = word_at(image, EFFECTS + (uint32_t)i * 2);
    b->countdown_a = image[COUNTDOWN_A];
    b->countdown_b = image[COUNTDOWN_B];
}

/* A sound memory image and its samples as a bank the driver can use. */
void music_bank_fill(SoundBank *b, const uint8_t image[0x10000])
{
    int e;

    memcpy(b->bytes, image, 0x10000);
    tables_read(b, image);
    noise_samples_make(b, image);
    for (e = 0; e < DRIVER_SAMPLES; e++) {
        uint16_t start = word_at(image, (uint16_t)(SAMPLE_DIRECTORY + e * 4));
        uint16_t loop = word_at(image, (uint16_t)(SAMPLE_DIRECTORY + e * 4 + 2));
        uint32_t size = 0;

        b->samples[e] = NULL;
        if (start < 0x200)
            continue;
        while ((uint32_t)start + size + 9 <= 0x10000 && size < 0x10000) {
            uint8_t header = image[(uint32_t)start + size];

            size += 9;
            if (header & 1)
                break;
        }
        if (size)
            b->samples[e] = sample_decode(image + start, size, loop >= start ? (uint32_t)(loop - start) : 0);
    }
}
