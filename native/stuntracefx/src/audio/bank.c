/*
 * bank.c: the bank the driver plays from, filled part by part as the sound's
 * data is loaded: instrument records read into instruments, samples decoded,
 * sequences placed at their positions, the effects' noise made. Run on the
 * game thread.
 */
#include <string.h>

#include "audio/samples.h"
#include "driver.h"
#include "music.h"

/* sequences the driver's rules look at to tell which race sounds are loaded */
enum { COUNTDOWN_A = 0xCB10, COUNTDOWN_B = 0xEE40 };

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
static void noise_samples_make(SoundBank *b)
{
    uint32_t i;

    memset(b->noise, 0, sizeof b->noise);
    for (i = 0; i + 3 < 0x10000; i++) {
        const uint8_t *at = b->bytes + i;

        if (at[0] == 0xE3 && at[1] == 0x23 && at[2] == 0xFD) {
            uint8_t header = (uint8_t)(at[3] & 0xFE);

            if (!b->noise[header >> 1])
                b->noise[header >> 1] = noise_make(header);
        }
    }
}

void bank_instruments(SoundBank *b, int first, const uint8_t *records, uint32_t size)
{
    uint32_t i;

    for (i = 0; (i + 1) * 6 <= size && first + i < 256; i++) {
        const uint8_t *r = records + i * 6;
        Instrument *in = &b->instruments[first + i];

        in->sample = r[0];
        in->adsr1 = r[1];
        in->adsr2 = r[2];
        in->gain = r[3];
        in->pitch_scale = (uint16_t)(r[4] << 8 | r[5]);
    }
}

void bank_notes(SoundBank *b, const uint8_t *notes, uint32_t size)
{
    if (size < sizeof b->gates + sizeof b->velocities)
        return;
    memcpy(b->gates, notes, sizeof b->gates);
    memcpy(b->velocities, notes + sizeof b->gates, sizeof b->velocities);
}

void bank_samples(SoundBank *b, int first, const uint8_t *directory, uint32_t directory_size,
                  const uint8_t *samples, uint32_t size, uint16_t start)
{
    uint32_t i;

    for (i = 0; (i + 1) * 4 <= directory_size && first + i < DRIVER_SAMPLES; i++) {
        const uint8_t *entry = directory + i * 4;
        uint16_t from = (uint16_t)(entry[0] | entry[1] << 8);
        uint16_t loop = (uint16_t)(entry[2] | entry[3] << 8);
        uint32_t at = (uint32_t)(from - start);

        /* an entry outside the set's samples is an unused one */
        b->samples[first + i] = from >= start && at < size
            ? sample_decode(samples + at, size - at, loop >= from ? (uint32_t)(loop - from) : 0)
            : NULL;
    }
}

void bank_sequences(SoundBank *b, uint16_t at, const uint8_t *data, uint32_t size)
{
    uint32_t i;

    for (i = 0; i < size; i++)
        b->bytes[(uint16_t)(at + i)] = data[i];
}

void bank_finish(SoundBank *b)
{
    b->countdown_a = b->bytes[COUNTDOWN_A];
    b->countdown_b = b->bytes[COUNTDOWN_B];
    noise_samples_make(b);
}
