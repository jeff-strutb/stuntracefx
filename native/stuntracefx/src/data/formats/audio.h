/*
 * audio.h: the sound's files under data/audio/, as the builder writes them
 * (builder/src/core/convert/convert_audio.c) and the game loads them
 * (data/sound_tables.c). Each starts with a SrfxFileHeader, whose `size` is
 * the bytes after it; little-endian.
 */
#ifndef SRFX_FORMAT_AUDIO_H
#define SRFX_FORMAT_AUDIO_H
#include <stdint.h>

#include "file.h"

#define SRFX_AUDIO_VERSION 1

/* "SPCM": a set of samples: `count` entries, then their 16-bit values. */
#define SRFX_AUDIO_SAMPLES "SPCM"
#define SRFX_SAMPLE_HZ 32000
typedef struct {
    uint32_t pcm;       /* where the first value is, in bytes from the file's start; one guard
                           value precedes it and three follow the last */
    uint32_t length;    /* values; 0: no sample in this slot */
    uint32_t loop;      /* where the end goes back to; `length`: no loop */
    uint32_t rate;      /* values a second at the note that plays it unchanged */
} SrfxSample;

/* The noise set (data/audio/samples/noise): a slot for each block header,
   by its bits 1-7. */
#define SRFX_NOISE_SLOTS 128

/* "SINS": `count` instruments. */
#define SRFX_AUDIO_INSTRUMENTS "SINS"
typedef struct {
    uint8_t sample;             /* bit 7: noise, at the clock in bits 0-4 */
    uint8_t adsr1, adsr2, gain;
    uint16_t pitch_scale;       /* 8.8 */
} SrfxInstrument;

/* "SNOT": one: a note's length and volume by its parameter byte. */
#define SRFX_AUDIO_NOTES "SNOT"
typedef struct {
    uint8_t gates[8], velocities[16];
} SrfxNotes;

/* "STAB": one: the sound program's own tables. */
#define SRFX_AUDIO_TABLES "STAB"
typedef struct {
    uint16_t effects[128];              /* each sound effect's data, by number - 1 */
    uint16_t songs[8];                  /* each song's pattern list */
    uint16_t position_pitch[8];         /* the positional sound: pitch steps by distance */
    uint8_t position_sides[8][2];       /* and its two sides by bearing */
    int8_t fir_sets[256][8];            /* the echo's filters */
} SrfxSoundTables;

/* "SSEQ": a song's or effects' sequences: where they go among the loaded
   sequences, then `count` bytes. */
#define SRFX_AUDIO_SEQUENCES "SSEQ"
typedef struct {
    uint16_t at, reserved;
} SrfxSequences;

#endif
