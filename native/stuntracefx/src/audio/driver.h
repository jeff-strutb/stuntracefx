/*
 * driver.h: the sound driver's state, shared by its music sequencer
 * (driver_music.c) and the game's sound rules (driver_race.c,
 * driver_battle.c). All of it lives on the audio thread.
 *
 * A bank's tables (instruments, songs, effects, echo filters, the positional
 * sound's steps) are read into native tables when it is made; the songs' and
 * effects' sequences keep their own format, a byte stream in which positions
 * are 16-bit offsets, as the data stores them.
 */
#ifndef STUNTRACEFX_DRIVER_H
#define STUNTRACEFX_DRIVER_H

#include <stdint.h>

#include "audio/synth.h"

#define DRIVER_VOICES 8
#define DRIVER_SAMPLES 256

/* the position the race's finish music starts its pattern list at */
enum { BANK_FINISH_PATTERN = 0xEE48 };

typedef struct {
    uint8_t sample;             /* bit 7: noise, at the clock in bits 0-4 */
    uint8_t adsr1, adsr2, gain;
    uint16_t pitch_scale;       /* 8.8 */
} Instrument;

/* A song and its samples, prepared on the game thread and handed over whole. */
typedef struct {
    uint8_t bytes[0x10000];                     /* the sequences */
    Instrument instruments[256];                /* percussion's continue past the melodic ones */
    uint8_t gates[8], velocities[16];           /* a note's length and volume by its parameter byte */
    uint16_t songs[256];                        /* each song's pattern list */
    uint16_t effects[128];                      /* each sound effect's data, by number - 1 */
    int8_t fir_sets[256][8];                    /* the echo's filters */
    uint16_t position_pitch[8];                 /* the positional sound: pitch steps by distance */
    uint8_t position_sides[16][2];              /* and its two sides by bearing */
    uint8_t countdown_a, countdown_b;           /* bytes whose values say which race sounds are loaded */
    const SynthSample *samples[DRIVER_SAMPLES];
    const SynthSample *noise[128];              /* source $23, by its block header's bits 1-7 */
} SoundBank;

typedef struct {
    uint16_t track;             /* position of the voice's next command; high byte 0: no track */
    uint8_t note_timer, note_keyoff;
    uint8_t sub_count;
    uint8_t volume_fade, pan_fade;
    uint8_t slide_steps, slide_delay;
    uint8_t vibrato_wait, vibrato_depth;
    uint8_t tremolo_wait, tremolo_depth;
    uint8_t vibrato_fade_step;
    uint8_t note_length, note_gate, note_velocity, instrument;
    uint16_t pitch_scale;       /* the instrument's tuning, 8.8 */
    uint16_t sub_return, sub_start;
    uint8_t env_steps, env_delay, env_dir, env_semitones;
    uint8_t vibrato_phase, vibrato_rate, vibrato_delay, vibrato_fade_len;
    uint8_t vibrato_fade_delta, vibrato_target;
    uint8_t tremolo_phase, tremolo_rate, tremolo_delay;
    uint8_t voice_transpose;
    uint16_t volume, volume_delta;      /* 8.8 */
    uint8_t volume_target, volume_out;
    uint16_t pan, pan_delta;            /* 8.8 */
    uint8_t pan_target, pan_flags;
    uint16_t pitch, slide_delta;        /* note number, 8.8 */
    uint8_t slide_target, tuning;
    uint8_t source;             /* the sample the next key-on plays */
} Voice;

typedef struct {
    const SoundBank *bank;
    Voice voice[DRIVER_VOICES];

    uint8_t current;            /* the voice being worked */
    uint8_t current_bit;
    uint8_t sfx_voices;         /* music voices an effect's channel holds silent */
    uint8_t song_request, song, song_last;
    uint8_t flags, track_flags;
    uint16_t pattern;
    uint8_t pattern_loops, pattern_delay;
    uint8_t music_acc, sfx_acc; /* the tempo accumulators */
    uint8_t key_on, key_off;    /* the music's voices */
    uint8_t noise_voices, pitch_mod_voices, echo_voices, echo_enable;
    uint8_t echo_delay, echo_feedback;
    uint8_t transpose;
    uint16_t tempo, tempo_delta;
    uint8_t tempo_fade, tempo_target;
    uint16_t master, master_delta;
    uint8_t master_fade, master_target;
    uint8_t volume_dirty;
    uint8_t percussion_base;
    uint16_t echo_left, echo_right, echo_delta_left, echo_delta_right;
    uint8_t echo_fade, echo_target_left, echo_target_right;
    uint8_t volume_scale;
    uint16_t random;

    /* the working values the tick's steps pass along */
    uint16_t value;             /* a pitch or pan being moved */
    uint8_t negative;           /* bit 7: the delta's sign */
    uint8_t moved;              /* bit 7: the value moved between ticks */
    int8_t  fir[8];             /* the echo's filter */
} Driver;

extern Driver d;

/* the driver's bank, or an empty one before the first */
const SoundBank *bank(void);

/* driver_music.c */
void driver_reset(void);
void driver_music_tick(void);
void driver_between_ticks(void);
void driver_output(void);
void driver_set_echo_delay(uint8_t delay);
void driver_set_instrument(Voice *v, uint8_t instrument);
void driver_music_pause(void);
void driver_keys_release(void);
uint8_t spc_div(uint16_t ya, uint8_t x);
uint8_t spc_div_quotient(uint8_t numerator, uint8_t x);
uint8_t bank_byte(uint16_t at);
uint16_t bank_word(uint16_t at);

#endif
