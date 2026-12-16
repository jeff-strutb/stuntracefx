/*
 * music.h: the game's music code on the engine: the sound driver run on the
 * audio thread, and what the game thread hands it.
 */
#ifndef STUNTRACEFX_MUSIC_H
#define STUNTRACEFX_MUSIC_H

#include <stdint.h>

#include "audio/driver.h"

/* game thread */
void music_request(int queue, uint8_t value);   /* 0: a sound or song (bit 7: player 2's); 1: a lasting sound's cue */
void music_requests_reset(void);                /* both queues emptied, the speeds 0 */
void music_song_start(uint8_t song);            /* a song at the next tick, ahead of the queue */
void music_frame(int hold, uint8_t speed2, uint8_t speed3);   /* a frame's end */
void music_bank_set(const SoundBank *loaded, int battle);      /* the driver starts on a copy of what is loaded */

/* game thread: a bank filled part by part (bank.c) */
void bank_instruments(SoundBank *b, int first, const uint8_t *records, uint32_t size);
void bank_notes(SoundBank *b, const uint8_t *notes, uint32_t size);
void bank_samples(SoundBank *b, int first, const uint8_t *directory, uint32_t directory_size,
                  const uint8_t *samples, uint32_t size, uint16_t start);      /* `start`: samples[0] in the directory */
void bank_sequences(SoundBank *b, uint16_t at, const uint8_t *data, uint32_t size);
void bank_finish(SoundBank *b);         /* after the parts: what comes from them as a whole */
void music_stop(void);                          /* the driver leaves, and waits for its next bank */
void music_pause(int on);                       /* the pause screen: the sound silent and the driver held, or on again */

/* audio thread */
void music_mix(float *lr, uint32_t frames);     /* the engine's stream: the driver's passes and the synth */
void music_pass(void);                          /* one 64-sample pass of the driver */

#endif
