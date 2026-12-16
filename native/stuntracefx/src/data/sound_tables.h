/*
 * sound_tables.h: the game's sound data: PCM samples, instruments, and the
 * songs' and effects' sequences, each a file under data/audio/
 * (data/formats/audio.h), ready to play. Which of them a load takes is
 * audio/sound.c.
 */
#ifndef STUNTRACEFX_DATA_SOUND_TABLES_H
#define STUNTRACEFX_DATA_SOUND_TABLES_H

#include "audio/synth.h"
#include "data/formats/audio.h"
#include "data/tables.h"

typedef struct {
    DataTable file;
    const void *body;           /* what follows its header */
    uint32_t count;             /* and the header's count */
} SoundFile;

typedef struct {
    DataTable file;
    SynthSample *sample;        /* a slot each, its values in the file; length 0: none */
    uint32_t count;
} SoundSamples;

typedef struct {
    SoundFile instruments, notes;
    SoundSamples samples;
} SoundEffects;

enum { SOUND_EFFECTS_A, SOUND_EFFECTS_B, SOUND_EFFECTS_C, SOUND_EFFECTS_D, SOUND_EFFECTS_SETS };
enum { SOUND_EXTRA_NONE, SOUND_EXTRA_A, SOUND_EXTRA_B, SOUND_EXTRA_C, SOUND_EXTRA_D, SOUND_EXTRA_SETS };
enum { SOUND_CARS = 5 };
enum {
    SOUND_SONG_COURSE_0, SOUND_SONG_COURSE_1, SOUND_SONG_COURSE_2, SOUND_SONG_COURSE_3, SOUND_SONG_COURSE_4,
    SOUND_SONG_COURSE_6, SOUND_SONG_COURSE_8, SOUND_SONG_COURSE_10, SOUND_SONG_COURSE_13, SOUND_SONG_COURSE_15,
    SOUND_SONG_COURSE_20, SOUND_SONG_COURSE_23,     /* by the first course that has it */
    SOUND_SONG_RACE, SOUND_SONG_TITLE, SOUND_SONG_CHAMPION, SOUND_SONG_STUNT_COUNTDOWN, SOUND_SONG_ALTERNATE,
    SOUND_SONGS
};

/* what every program of the sound starts from */
extern SoundFile sound_program;                 /* SrfxSoundTables */
extern SoundFile sound_base_instruments, sound_effect_sequences, sound_countdown_sequences;
extern SoundSamples sound_base_samples, sound_noise;

extern SoundEffects sound_effects[SOUND_EFFECTS_SETS];  /* a course's effects */
extern SoundSamples sound_extra[SOUND_EXTRA_SETS];      /* a course's extra sounds (none: no file) */
extern SoundSamples sound_music[SOUND_CARS];            /* the music's samples, by car */
extern SoundSamples sound_music2[2];                    /* and its second set: cars 0-3, car 4 */
extern SoundFile sound_songs[SOUND_SONGS];              /* SrfxSequences */

void sound_tables_load(void);

#endif
