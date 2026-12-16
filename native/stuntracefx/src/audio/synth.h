/*
 * synth.h: the game's sound, made by the game: voices that play 16-bit PCM
 * samples at a rate, shaped by an envelope and a gain for each side, some of
 * them through an echo, mixed into the engine's stream (nshvc_music.mix).
 * Everything here runs on the audio thread, at SYNTH_HZ.
 */
#ifndef STUNTRACEFX_SYNTH_H
#define STUNTRACEFX_SYNTH_H

#include <stdint.h>

#include "nshvc/nshvc.h"

#if NSHVC_VERSION_MAJOR < 6 || (NSHVC_VERSION_MAJOR == 6 && NSHVC_VERSION_MINOR < 24)
#error "Stunt Race FX makes its own sound through nshvc_music.mix: nativeshvc 6.24 or later"
#endif

#define SYNTH_HZ NSHVC_SOUND_HZ
#define SYNTH_VOICES 16

/* A sample: its PCM, and where its end goes back to (loop < length), or none
   (loop == length). One guard value before the start and three after the end
   hold what the interpolation reads there. */
typedef struct {
    const int16_t *pcm;         /* pcm[0] is the first value; pcm[-1] and pcm[length..length+2] are guards */
    uint32_t length, loop;
} SynthSample;

/* How a voice's level moves. ADSR: a rise to full, a fall to the sustain
   level, then a slower fall while held. The others hold a level, or move it
   steadily up or down for as long as the note is held. Every key-off ends in
   the same short release. */
enum { ENV_ADSR, ENV_LEVEL, ENV_FALL_LINEAR, ENV_FALL_CURVED, ENV_RISE_LINEAR, ENV_RISE_BENT };

typedef struct {
    uint8_t kind;
    float rise;                 /* ADSR: level gained a sample (0 to 1 full) */
    float fall;                 /* ADSR: level kept a sample while falling to `sustain` */
    float sustain;              /* ADSR: where the first fall ends */
    float hold_fall;            /* ADSR: level kept a sample after that, while held */
    float level;                /* ENV_LEVEL: the level */
    float step;                 /* the linear kinds: level a sample; ENV_FALL_CURVED: level kept a sample */
} SynthEnvelope;

/* the voices */
void synth_key_on(int v, const SynthSample *sample);
void synth_key_off(int v);
void synth_rate(int v, float rate);             /* sample values a frame: 1 plays it at SYNTH_HZ */
void synth_gain(int v, float left, float right);        /* negative inverts that side */
void synth_envelope(int v, const SynthEnvelope *e);
void synth_route(int v, int noise, int echo);   /* noise in place of the sample; through the echo */
int  synth_playing(int v);                      /* the voice still sounds */

/* the whole */
void synth_volume(float left, float right);
void synth_noise_hz(float hz);                  /* how often the noise takes a new value; 0 holds it */
void synth_echo(uint32_t delay_frames, float feedback, float left, float right, const float taps[8]);
void synth_echo_writes(int on);                 /* the echo line takes new sound, or holds what it has */
void synth_silence(void);                       /* every voice stopped, the echo line cleared */
void synth_render(float *lr, uint32_t frames);  /* mixed into lr */

#endif
