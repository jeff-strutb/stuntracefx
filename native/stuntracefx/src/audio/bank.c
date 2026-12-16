/*
 * bank.c: the bank the driver plays from, filled part by part from the
 * sound's loaded files. Run on the game thread.
 */
#include <string.h>

#include "driver.h"
#include "music.h"

/* sequences the driver's rules look at to tell which race sounds are loaded */
enum { COUNTDOWN_A = 0xCB10, COUNTDOWN_B = 0xEE40 };

void bank_instruments(SoundBank *b, int first, const Instrument *instruments, uint32_t count)
{
    if (first + count > 256)
        count = 256 - (uint32_t)first;
    memcpy(b->instruments + first, instruments, count * sizeof *instruments);
}

void bank_notes(SoundBank *b, const SrfxNotes *notes)
{
    memcpy(b->gates, notes->gates, sizeof b->gates);
    memcpy(b->velocities, notes->velocities, sizeof b->velocities);
}

void bank_samples(SoundBank *b, int first, const SynthSample *set, uint32_t count)
{
    uint32_t i;

    for (i = 0; i < count && first + i < DRIVER_SAMPLES; i++)
        b->samples[first + i] = set[i].length ? &set[i] : NULL;
}

void bank_noise(SoundBank *b, const SynthSample *set, uint32_t count)
{
    uint32_t i;

    for (i = 0; i < SRFX_NOISE_SLOTS; i++)
        b->noise[i] = i < count && set[i].length ? &set[i] : NULL;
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
}
