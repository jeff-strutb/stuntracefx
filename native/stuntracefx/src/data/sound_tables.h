/*
 * sound_tables.h: the game's sound data: samples, instruments, and the songs'
 * and effects' sequences, each a named file (data/sound/). What each file
 * holds:
 *
 *   samples              BRR sample blocks, one sample after another
 *   directory            4 bytes a sample: the words where it starts and
 *                        where it loops, counted as SoundSamples.start says
 *   instruments          6 bytes each: sample, ADSR (2), gain, pitch scale
 *                        (high byte first)
 *   notes                a note's 8 gate times and 16 velocities
 *   effect_table         128 words: each sound effect's sequence
 *   song_table           8 words: each song's pattern list
 *   echo_filters         8 signed taps a filter
 *   positions            the positional sound's 8 pitch steps (words) and its
 *                        8 pairs of side volumes
 *   *_sequences, songs/  byte streams; their words are positions among all the
 *                        loaded sequences (the pos each file is loaded at)
 *
 * Which of them a load takes, and where they go, is audio/sound.c.
 */
#ifndef STUNTRACEFX_DATA_SOUND_TABLES_H
#define STUNTRACEFX_DATA_SOUND_TABLES_H

#include "data/tables.h"

typedef struct {
    DataTable directory, samples;
    uint16_t start;             /* the directory's number for the first byte of `samples` */
} SoundSamples;

typedef struct {
    DataTable instruments, notes;
    SoundSamples samples;
} SoundEffects;

typedef struct {
    DataTable data;
    uint8_t packed;             /* packed, and unpacked: its length, position and bytes */
} SoundSong;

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
extern DataTable sound_base_instruments, sound_effect_table, sound_song_table, sound_echo_filters, sound_positions,
                 sound_effect_sequences, sound_countdown_sequences;
extern SoundSamples sound_base_samples;

extern SoundEffects sound_effects[SOUND_EFFECTS_SETS];  /* a course's effects */
extern SoundSamples sound_extra[SOUND_EXTRA_SETS];      /* a course's extra sounds (none: no file) */
extern SoundSamples sound_music[SOUND_CARS];            /* the music's samples, by car */
extern SoundSamples sound_music2[2];                    /* and its second set: cars 0-3, car 4 */
extern SoundSong sound_songs[SOUND_SONGS];

void sound_tables_load(void);

#endif
